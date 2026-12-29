// SPDX-License-Identifier: MIT
#include "DocumentController.h"
#include "DocumentBackup.h"
#include "PhotoImage.h"

#include <QBuffer>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMap>
#include <QSettings>
#include <QUrl>
#include <QThread>
#include <QtGui/QImage>
#include <QtGui/QTransform>

#include <bb/cascades/Application>
#include <bb/cascades/Image>
#include <bb/cascades/Invocation>
#include <bb/cascades/InvokeQuery>
#include <bb/system/InvokeManager>
#include <bb/system/InvokeRequest>
#include <bb/system/InvokeTargetReply>

namespace {

const int MinPinLength = 6;
const int MinBackupPasswordLength = 10;
const int MaxPhotoSide = 2048;
const int FreeAttempts = 5;

QString fromStd(const std::string &s)
{
    return QString::fromUtf8(s.data(), static_cast<int>(s.size()));
}

std::string toStd(const QString &s)
{
    const QByteArray utf8 = s.toUtf8();
    return std::string(utf8.constData(), static_cast<size_t>(utf8.size()));
}

std::string trimmed(const QVariant &value)
{
    return toStd(value.toString().trimmed());
}

// The event for the Calendar, in the app's private folder; removed when the app is back or starts.
QString reminderPath()
{
    return QDir::homePath() + "/reminder.ics";
}

// BB10 apps see the shared storage as ./shared (needs access_shared).
QString backupFolder()
{
    return QDir::currentPath() + "/shared/documents/Wallet10";
}

// The same password must work when another keyboard composes its accents differently.
std::string backupPassword(const QString &password)
{
    return toStd(password.normalized(QString::NormalizationForm_C));
}

std::string today()
{
    return toStd(QDate::currentDate().toString("yyyy-MM-dd"));
}

bool encodeJpeg(const QImage &image, std::string *jpeg)
{
    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "JPG", 88))
        return false;
    jpeg->assign(bytes.constData(), static_cast<size_t>(bytes.size()));
    return true;
}

} // namespace

// Key derivation off the UI thread. Uses only QThread's own signals, so it needs no moc.
class PinJob : public QThread
{
public:
    enum Kind { Create, Unlock, Change };

    PinJob(Kind k, QObject *parent) : QThread(parent), kind(k), result(pinvault::Failed) {}
    virtual ~PinJob()
    {
        pinvault::wipe(&pin);
        pinvault::wipe(&newPin);
    }

    Kind kind;
    std::string pin;       // current PIN (Unlock, Change)
    std::string newPin;    // Create, Change
    std::string keyFile;   // in: current; out: new one for Create and Change
    pinvault::DataKey key;
    pinvault::Result result;

protected:
    virtual void run()
    {
        if (kind != Create) {
            result = pinvault::unlock(keyFile, pin, &key);
            if (kind == Unlock || result != pinvault::Ok)
                return;
        }
        const unsigned iterations = pinvault::calibrateIterations(1000, 50000, 2000000);
        result = kind == Create ? pinvault::create(newPin, iterations, &key, &keyFile)
                                : pinvault::rewrap(key, newPin, iterations, &keyFile);
    }
};

// Writes or reads a backup off the UI thread, with copies of what it needs from the store.
class BackupJob : public QThread
{
public:
    BackupJob(bool restoring, const DocumentStore &store, QObject *parent)
        : QThread(parent), restore(restoring), documents(store.documents()), already(0),
          result(documentbackup::Failed), m_directory(store.directory()), m_key(store.key())
    {
    }
    virtual ~BackupJob() { pinvault::wipe(&password); }

    bool restore;
    std::string path;
    std::string password;
    std::vector<wallet::Document> documents; // in: the store's list; out after a restore: the new ones
    size_t already;                          // documents of the backup that were in the list
    documentbackup::Result result;

protected:
    virtual void run()
    {
        if (!restore) {
            const unsigned iterations = pinvault::calibrateIterations(2000, 200000, 2000000);
            result = documentbackup::write(path, password, iterations, documents, m_directory, m_key);
            return;
        }
        std::vector<std::string> present;
        for (size_t i = 0; i < documents.size(); ++i)
            present.push_back(documents[i].id);
        std::vector<wallet::Document> added;
        result = documentbackup::read(path, password, present, m_directory, m_key, &added, &already);
        documents.swap(added);
    }

private:
    std::string m_directory;
    pinvault::DataKey m_key;
};

DocumentController::DocumentController(QObject *parent)
    : QObject(parent), m_store(toStd(QDir::homePath() + "/documents")), m_job(0), m_backup(0), m_invoke(new bb::system::InvokeManager(this)),
      m_covered(false), m_asleep(false), m_awaySince(0)
{
    clearCaptures();
    QFile::remove(reminderPath());
    m_awayTimer.setSingleShot(true);
    connect(&m_awayTimer, SIGNAL(timeout()), this, SLOT(onAwayTimeout()));
    QObject *app = bb::cascades::Application::instance();
    connect(app, SIGNAL(thumbnail()), this, SLOT(onCovered()));
    connect(app, SIGNAL(invisible()), this, SLOT(onCovered()));
    connect(app, SIGNAL(asleep()), this, SLOT(onAsleep()));
    connect(app, SIGNAL(fullscreen()), this, SLOT(onUncovered()));
    connect(app, SIGNAL(awake()), this, SLOT(onAwake()));
}

DocumentController::~DocumentController()
{
    if (m_job)
        m_job->wait();
    if (m_backup)
        m_backup->wait();
    m_store.lock();
    clearCaptures();
}

int DocumentController::lockMinutes() const
{
    const int minutes = QSettings().value("documents/lockMinutes", 5).toInt();
    return qBound(0, minutes, 60);
}

void DocumentController::setLockMinutes(int minutes)
{
    if (minutes == lockMinutes())
        return;
    QSettings().setValue("documents/lockMinutes", qBound(0, minutes, 60));
    Q_EMIT lockMinutesChanged();
}

// --- PIN -------------------------------------------------------------------------------------

QString DocumentController::checkNewPin(const QString &pin, const QString &repeated) const
{
    if (pin.length() < MinPinLength)
        return tr("Use at least %1 characters. Letters make it much stronger.").arg(MinPinLength);
    if (pin != repeated)
        return tr("The two PINs are not the same.");
    return QString();
}

int DocumentController::blockedSeconds() const
{
    QSettings settings;
    const uint until = settings.value("documents/blockedUntil", 0).toUInt();
    const uint now = QDateTime::currentDateTime().toTime_t();
    // Never longer than the longest wait, in case the clock was set back.
    return until > now ? int(qMin(until - now, 900u)) : 0;
}

void DocumentController::noteFailure()
{
    QSettings settings;
    const int failures = settings.value("documents/failures", 0).toInt() + 1;
    settings.setValue("documents/failures", failures);
    if (failures >= FreeAttempts) {
        // 30 s, 60 s, 120 s ... up to 15 minutes.
        const int wait = qMin(900, 30 << qMin(failures - FreeAttempts, 5));
        settings.setValue("documents/blockedUntil", QDateTime::currentDateTime().toTime_t() + uint(wait));
    }
    settings.sync();
}

void DocumentController::clearFailures()
{
    QSettings settings;
    settings.remove("documents/failures");
    settings.remove("documents/blockedUntil");
}

void DocumentController::start(PinJob *job)
{
    m_job = job;
    connect(job, SIGNAL(finished()), this, SLOT(onJobFinished()));
    job->start();
    Q_EMIT stateChanged();
}

QString DocumentController::createPin(const QString &pin, const QString &repeated)
{
    if (busy() || hasVault())
        return tr("Please wait.");
    const QString problem = checkNewPin(pin, repeated);
    if (!problem.isEmpty())
        return problem;
    PinJob *job = new PinJob(PinJob::Create, this);
    job->newPin = toStd(pin);
    start(job);
    return QString();
}

QString DocumentController::unlock(const QString &pin)
{
    if (busy())
        return tr("Please wait.");
    const int wait = blockedSeconds();
    if (wait > 0)
        return tr("Too many wrong PINs. Try again in %1 seconds.").arg(wait);
    if (pin.isEmpty())
        return tr("Enter your PIN.");
    PinJob *job = new PinJob(PinJob::Unlock, this);
    job->pin = toStd(pin);
    if (!m_store.readKeyFile(&job->keyFile)) {
        delete job;
        return tr("The key file could not be read.");
    }
    start(job);
    return QString();
}

QString DocumentController::changePin(const QString &oldPin, const QString &pin, const QString &repeated)
{
    if (busy() || !unlocked())
        return tr("Please wait.");
    const int wait = blockedSeconds();
    if (wait > 0)
        return tr("Too many wrong PINs. Try again in %1 seconds.").arg(wait);
    const QString problem = checkNewPin(pin, repeated);
    if (!problem.isEmpty())
        return problem;
    PinJob *job = new PinJob(PinJob::Change, this);
    job->pin = toStd(oldPin);
    job->newPin = toStd(pin);
    if (!m_store.readKeyFile(&job->keyFile)) {
        delete job;
        return tr("The key file could not be read.");
    }
    start(job);
    return QString();
}

void DocumentController::onJobFinished()
{
    PinJob *job = m_job;
    if (!job)
        return;
    m_job = 0;
    QString error;
    if (job->result == pinvault::WrongPin) {
        noteFailure();
        const int wait = blockedSeconds();
        error = wait > 0 ? tr("Wrong PIN. Try again in %1 seconds.").arg(wait) : tr("Wrong PIN.");
    } else if (job->result != pinvault::Ok) {
        error = tr("The PIN could not be processed.");
    } else if (job->kind == PinJob::Create) {
        if (!m_store.initialise(job->key, job->keyFile))
            error = tr("The encrypted storage could not be created.");
    } else if (job->kind == PinJob::Change) {
        if (!m_store.replaceKeyFile(job->keyFile))
            error = tr("The new PIN could not be saved. The old one still works.");
    } else if (!m_store.open(job->key)) {
        error = tr("The PIN is right, but the document list is damaged.");
    }
    if (job->result == pinvault::Ok)
        clearFailures();
    job->deleteLater();

    // The app may have been left while the PIN was being checked.
    if (m_awaySince != 0 && m_store.isOpen() && !m_awayTimer.isActive()) {
        if (lockMinutes() == 0)
            m_store.lock();
        else
            m_awayTimer.start(lockMinutes() * 60000);
    }
    Q_EMIT stateChanged();
    Q_EMIT documentsChanged();
    Q_EMIT pinFinished(error);
}

void DocumentController::lock()
{
    if (!m_store.isOpen())
        return;
    m_store.lock();
    m_awayTimer.stop();
    clearCaptures();
    Q_EMIT stateChanged();
    Q_EMIT locked();
}

bool DocumentController::resetAll()
{
    if (busy())
        return false;
    const bool ok = m_store.destroy();
    clearCaptures();
    if (ok)
        clearFailures();
    Q_EMIT stateChanged();
    Q_EMIT documentsChanged();
    return ok;
}

// --- Auto-lock -------------------------------------------------------------------------------

void DocumentController::onCovered()
{
    m_covered = true;
    presenceChanged();
}

void DocumentController::onUncovered()
{
    m_covered = false;
    m_asleep = false;
    QFile::remove(reminderPath());
    presenceChanged();
}

void DocumentController::onAsleep()
{
    m_asleep = true;
    presenceChanged();
}

void DocumentController::onAwake()
{
    m_asleep = false;
    presenceChanged();
}

void DocumentController::presenceChanged()
{
    const bool away = m_covered || m_asleep;
    const uint now = QDateTime::currentDateTime().toTime_t();
    if (m_awaySince != 0) {
        // The timer may not have run while the phone slept, so check the clock as well.
        if (now < m_awaySince || now - m_awaySince >= uint(lockMinutes()) * 60)
            lock();
        if (!away) {
            m_awaySince = 0;
            m_awayTimer.stop();
        }
    } else if (away) {
        m_awaySince = now;
        if (lockMinutes() == 0)
            lock();
        else if (m_store.isOpen())
            m_awayTimer.start(lockMinutes() * 60000);
    }
}

void DocumentController::onAwayTimeout()
{
    if (m_awaySince != 0)
        lock();
}

// --- Documents -------------------------------------------------------------------------------

QVariantMap DocumentController::toVariant(const wallet::Document &document) const
{
    QVariantMap map;
    map["id"] = fromStd(document.id);
    map["type"] = fromStd(document.type);
    map["typeLabel"] = typeLabel(fromStd(document.type));
    map["title"] = fromStd(document.title);
    map["number"] = fromStd(document.number);
    map["holder"] = fromStd(document.holder);
    map["issuer"] = fromStd(document.issuer);
    map["expiry"] = fromStd(document.expiry);
    map["notes"] = fromStd(document.notes);
    map["hasFront"] = !document.frontFile.empty();
    map["hasBack"] = !document.backFile.empty();

    const std::string now = today();
    const wallet::ExpiryState state = wallet::expiryState(document, now);
    const int left = static_cast<int>(wallet::daysBetween(now, document.expiry));
    QString key = "none";
    QString text;
    if (state == wallet::ExpiryPassed) {
        key = "passed";
        text = tr("Expired on %1").arg(fromStd(document.expiry));
    } else if (state == wallet::ExpirySoon) {
        key = "soon";
        text = left == 0 ? tr("Expires today")
                         : (left == 1 ? tr("Expires tomorrow") : tr("Expires in %1 days").arg(left));
    } else if (state == wallet::ExpiryOk) {
        key = "ok";
        text = tr("Valid until %1").arg(fromStd(document.expiry));
    }
    map["expiryState"] = key;
    map["expiryText"] = text;
    return map;
}

QVariantList DocumentController::documents() const
{
    // Sorted by title, ignoring case.
    QMap<QString, QVariant> sorted;
    const std::vector<wallet::Document> &all = m_store.documents();
    for (size_t i = 0; i < all.size(); ++i)
        sorted.insertMulti(fromStd(all[i].title).toLower(), toVariant(all[i]));
    return sorted.values();
}

QVariantMap DocumentController::document(const QString &id) const
{
    wallet::Document found;
    return m_store.find(toStd(id), &found) ? toVariant(found) : QVariantMap();
}

QVariantMap DocumentController::save(const QVariantMap &map)
{
    QVariantMap result;
    wallet::Document d;
    d.id = trimmed(map.value("id"));
    d.type = trimmed(map.value("type"));
    d.title = trimmed(map.value("title"));
    d.number = trimmed(map.value("number"));
    d.holder = trimmed(map.value("holder"));
    d.issuer = trimmed(map.value("issuer"));
    d.expiry = trimmed(map.value("expiry"));
    d.notes = trimmed(map.value("notes"));
    if (d.title.empty())
        d.title = toStd(typeLabel(fromStd(d.type)));
    if (!d.expiry.empty() && !wallet::isValidDate(d.expiry))
        result["error"] = tr("The expiry date is not valid.");
    else if (!m_store.put(&d))
        result["error"] = tr("The document could not be saved.");
    else
        result["error"] = QString();
    result["id"] = fromStd(d.id);
    if (result["error"].toString().isEmpty())
        Q_EMIT documentsChanged();
    return result;
}

bool DocumentController::remove(const QString &id)
{
    const bool ok = m_store.remove(toStd(id));
    if (ok)
        Q_EMIT documentsChanged();
    return ok;
}

QString DocumentController::removedTitle() const
{
    return fromStd(m_store.removedTitle());
}

bool DocumentController::undoRemove()
{
    const bool ok = m_store.restoreRemoved();
    if (ok)
        Q_EMIT documentsChanged();
    return ok;
}

// --- Photos ----------------------------------------------------------------------------------

QVariant DocumentController::photo(const QString &id, bool front) const
{
    std::string jpeg;
    if (!m_store.photo(toStd(id), front, &jpeg))
        return QVariant();
    const QByteArray bytes(jpeg.data(), static_cast<int>(jpeg.size()));
    pinvault::wipe(&jpeg);
    return QVariant::fromValue(bb::cascades::Image(bytes));
}

QString DocumentController::importPhoto(const QString &id, bool front, const QString &path, bool deleteSource)
{
    const QString local = path.startsWith("file://") ? path.mid(7) : path;
    QByteArray bytes;
    QFile file(local);
    if (file.open(QIODevice::ReadOnly)) {
        bytes = file.readAll();
        file.close();
    }
    if (deleteSource)
        QFile::remove(local);
    if (!m_store.isOpen())
        return tr("The documents were locked. Unlock them and try again.");

    const QImage image = readPhoto(bytes, MaxPhotoSide);
    if (image.isNull())
        return tr("Could not read this picture.");

    std::string jpeg;
    const bool ok = encodeJpeg(image, &jpeg) && m_store.setPhoto(toStd(id), front, jpeg);
    pinvault::wipe(&jpeg);
    if (!ok)
        return tr("The photo could not be saved.");
    Q_EMIT documentsChanged();
    return QString();
}

bool DocumentController::rotatePhoto(const QString &id, bool front)
{
    std::string jpeg;
    if (!m_store.photo(toStd(id), front, &jpeg))
        return false;
    const QImage image = QImage::fromData(reinterpret_cast<const uchar *>(jpeg.data()), static_cast<int>(jpeg.size()));
    QTransform turn;
    turn.rotate(90);
    const bool ok = !image.isNull() && encodeJpeg(image.transformed(turn), &jpeg)
                    && m_store.setPhoto(toStd(id), front, jpeg);
    pinvault::wipe(&jpeg);
    if (ok)
        Q_EMIT documentsChanged();
    return ok;
}

bool DocumentController::removePhoto(const QString &id, bool front)
{
    const bool ok = m_store.removePhoto(toStd(id), front);
    if (ok)
        Q_EMIT documentsChanged();
    return ok;
}

QString DocumentController::captureFolder()
{
    const QString folder = QDir::homePath() + "/capture";
    QDir().mkpath(folder);
    return folder;
}

// Plain pictures the camera page left behind (e.g. the app was closed right after the shot).
void DocumentController::clearCaptures() const
{
    QDir folder(QDir::homePath() + "/capture");
    const QStringList names = folder.entryList(QDir::Files);
    for (int i = 0; i < names.size(); ++i)
        folder.remove(names.at(i));
}

// --- Calendar --------------------------------------------------------------------------------

QString DocumentController::reminderDay(const QString &id) const
{
    const QDate expiry = QDate::fromString(document(id).value("expiry").toString(), "yyyy-MM-dd");
    const QDate now = QDate::currentDate();
    if (!expiry.isValid() || expiry < now)
        return QString();
    const QDate early = expiry.addDays(-30);
    return (early > now ? early : expiry).toString("yyyy-MM-dd");
}

QString DocumentController::remindInCalendar(const QString &id)
{
    const QString day = reminderDay(id);
    if (day.isEmpty())
        return tr("There is no expiry date to remind you of.");
    const QVariantMap map = document(id);
    const QString nextDay = QDate::fromString(day, "yyyy-MM-dd").addDays(1).toString("yyyy-MM-dd");
    const QString text = tr("%1 expires on %2").arg(map.value("title").toString(), map.value("expiry").toString());
    const QString now = QDateTime::currentDateTime().toUTC().toString("yyyyMMdd'T'hhmmss'Z'");
    const std::string ics = wallet::calendarEvent(toStd(id + "-" + day + "@wallet10"), toStd(now), toStd(day), toStd(nextDay), toStd(text));
    QFile file(reminderPath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)
        || file.write(ics.data(), static_cast<qint64>(ics.size())) != static_cast<qint64>(ics.size()))
        return tr("The Calendar could not be opened.");
    file.close();
    bb::system::InvokeRequest request;
    request.setAction("bb.action.OPEN");
    request.setMimeType("text/calendar");
    request.setUri(QUrl::fromLocalFile(reminderPath()));
    bb::system::InvokeTargetReply *reply = m_invoke->invoke(request);
    if (!reply)
        return tr("The Calendar could not be opened.");
    reply->setParent(this);
    connect(reply, SIGNAL(finished()), this, SLOT(onCalendarAnswered()));
    return QString();
}

void DocumentController::onCalendarAnswered()
{
    bb::system::InvokeTargetReply *reply = qobject_cast<bb::system::InvokeTargetReply *>(sender());
    if (!reply)
        return;
    if (reply->error() != bb::system::InvokeReplyError::None) {
        QFile::remove(reminderPath());
        Q_EMIT calendarFailed(tr("The Calendar could not be opened.") + QString(" (%1)").arg(static_cast<int>(reply->error())));
    }
    reply->deleteLater();
}

// --- Backup ----------------------------------------------------------------------------------

QString DocumentController::saveBackup(const QString &password, const QString &repeated)
{
    if (busy() || !unlocked())
        return tr("Please wait.");
    if (m_store.documents().empty())
        return tr("There are no documents to save.");
    if (password.length() < MinBackupPasswordLength)
        return tr("Use a password of at least %1 characters, for example a few words.").arg(MinBackupPasswordLength);
    if (password != repeated)
        return tr("The two passwords are not the same.");
    if (!QDir().mkpath(backupFolder()))
        return tr("The Documents folder is not accessible.");
    m_backup = new BackupJob(false, m_store, this);
    m_backup->path = toStd(backupFolder() + "/documents-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".w10d");
    m_backup->password = backupPassword(password);
    connect(m_backup, SIGNAL(finished()), this, SLOT(onBackupFinished()));
    m_backup->start();
    Q_EMIT stateChanged();
    return QString();
}

QString DocumentController::restoreBackup(const QString &path, const QString &password)
{
    if (busy() || !unlocked())
        return tr("Please wait.");
    if (path.isEmpty())
        return tr("Choose a backup file first.");
    if (password.isEmpty())
        return tr("Enter the password of the backup.");
    m_backup = new BackupJob(true, m_store, this);
    m_backup->path = toStd(path.startsWith("file://") ? path.mid(7) : path);
    m_backup->password = backupPassword(password);
    connect(m_backup, SIGNAL(finished()), this, SLOT(onBackupFinished()));
    m_backup->start();
    Q_EMIT stateChanged();
    return QString();
}

void DocumentController::onBackupFinished()
{
    BackupJob *job = m_backup;
    if (!job)
        return;
    m_backup = 0;
    bool ok = job->result == documentbackup::Ok;
    const int count = static_cast<int>(job->documents.size());
    QString message, path;
    if (job->result == documentbackup::WrongPassword) {
        message = tr("Wrong password.");
    } else if (job->result == documentbackup::NotABackup) {
        message = tr("This is not a Wallet10 document backup, or it was made by a newer version.");
    } else if (job->result == documentbackup::Damaged) {
        message = tr("The backup file is damaged. Nothing was restored.");
    } else if (job->result == documentbackup::PhotoMissing) {
        message = tr("A photo could not be read, so no backup was made. If you were just changing photos, try again.");
    } else if (!ok) {
        message = job->restore ? tr("The backup could not be read. Nothing was restored.")
                               : tr("The backup could not be written. Is there enough free space?");
    } else if (!job->restore) {
        path = fromStd(job->path);
        message = tr("Documents saved: %1").arg(count);
    } else if (!m_store.isOpen()) {
        ok = false;
        message = tr("The documents were locked before the restore ended. Unlock them and try again.");
    } else if (count > 0 && !m_store.adopt(job->documents)) {
        ok = false;
        message = tr("The documents could not be saved. Nothing was restored.");
    } else {
        message = tr("Documents added: %1. Already here and left as they are: %2.").arg(count).arg(static_cast<int>(job->already));
    }
    const bool added = ok && job->restore && count > 0;
    job->deleteLater();
    Q_EMIT stateChanged();
    if (added)
        Q_EMIT documentsChanged();
    Q_EMIT backupFinished(ok, message, path);
}

QString DocumentController::newestBackup() const
{
    const QDir folder(backupFolder());
    const QStringList names = folder.entryList(QStringList("*.w10d"), QDir::Files, QDir::Time);
    return names.isEmpty() ? QString() : folder.absoluteFilePath(names.first());
}

void DocumentController::shareBackup(const QString &path)
{
    using namespace bb::cascades;
    // Other apps cannot follow our own ./shared, only the real folder.
    const QString shared = "/accounts/1000/shared/documents/Wallet10/" + path.section('/', -1);
    Invocation *invocation = Invocation::create(InvokeQuery::create().parent(this)
                                                    .uri(QUrl::fromLocalFile(shared))
                                                    .mimeType("application/octet-stream")
                                                    .invokeActionId("bb.action.SHARE"));
    invocation->setParent(this);
    connect(invocation, SIGNAL(armed()), this, SLOT(onShareArmed()));
    connect(invocation, SIGNAL(finished()), invocation, SLOT(deleteLater()));
}

void DocumentController::onShareArmed()
{
    bb::cascades::Invocation *invocation = qobject_cast<bb::cascades::Invocation *>(sender());
    if (invocation)
        invocation->trigger("bb.action.SHARE");
}

// --- Types -----------------------------------------------------------------------------------

QStringList DocumentController::typeKeys() const
{
    return QStringList() << "id" << "passport" << "driving" << "student" << "health" << "address" << "other";
}

QString DocumentController::typeLabel(const QString &key) const
{
    if (key == "id")       return tr("ID card");
    if (key == "passport") return tr("Passport");
    if (key == "driving")  return tr("Driving licence");
    if (key == "student")  return tr("Student card");
    if (key == "health")   return tr("Health insurance card");
    if (key == "address")  return tr("Address card");
    return tr("Other document");
}
