// SPDX-License-Identifier: MIT
#include "CardController.h"
#include "PhotoImage.h"

#include "wallet/Backup.h"
#include "wallet/BarcodeFormat.h"
#include "wallet/CatimaImporter.h"
#include "wallet/CardRepository.h"
#include "wallet/CardValidator.h"
#include "wallet/Clock.h"
#include "wallet/PointsTransaction.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QtGui/QImage>
#include <QSettings>

#include <bb/ApplicationInfo>
#include <bb/system/InvokeManager>
#include <bb/system/InvokeRequest>
#include <bb/system/InvokeTargetReply>
#include <vector>

namespace {

QString fromStd(const std::string &s)
{
    return QString::fromUtf8(s.data(), static_cast<int>(s.size()));
}

std::string toStd(const QString &s)
{
    const QByteArray utf8 = s.trimmed().toUtf8();
    return std::string(utf8.constData(), static_cast<size_t>(utf8.size()));
}

QString colorToHex(uint32_t argb)
{
    return QString("#%1").arg(argb & 0xFFFFFFu, 6, 16, QChar('0'));
}

uint32_t hexToColor(const QString &hex, uint32_t fallback)
{
    QString digits = hex.trimmed();
    if (digits.startsWith('#'))
        digits = digits.mid(1);
    if (digits.length() != 6)
        return fallback;
    bool ok = false;
    const uint rgb = digits.toUInt(&ok, 16);
    return ok ? (static_cast<uint32_t>(rgb) | 0xFF000000u) : fallback;
}

int64_t toId(const QVariant &value)
{
    bool ok = false;
    const qlonglong id = value.toLongLong(&ok);
    return ok ? static_cast<int64_t>(id) : 0;
}

QString photoFile(const QString &owner, const char *side)
{
    return QDir::homePath() + "/photos/" + owner + "-" + side + ".jpg";
}

const char *const kPhotoSides[2] = { "front", "back" };

// Moves both photos of a card, replacing what is there. The last deleted card's
// photos wait as "removed-front/back.jpg" for Undo.
void movePhotos(const QString &from, const QString &to)
{
    for (int s = 0; s < 2; ++s) {
        QFile::remove(photoFile(to, kPhotoSides[s]));
        QFile::rename(photoFile(from, kPhotoSides[s]), photoFile(to, kPhotoSides[s]));
    }
}

} // namespace

CardController::CardController(wallet::CardRepository *repository, const wallet::Clock &clock,
                               QObject *parent)
    : QObject(parent), m_repository(repository), m_clock(clock), m_hasRemoved(false), m_removedWasFavourite(false)
{
    // Undo does not survive a restart, so the last deleted card's photos can go.
    for (int s = 0; s < 2; ++s)
        QFile::remove(photoFile("removed", kPhotoSides[s]));
}

QString CardController::sortMode() const
{
    const QString mode = QSettings().value("cards/sort", "name").toString();
    return (mode == "issuer" || mode == "used") ? mode : QString("name");
}

void CardController::setSortMode(const QString &mode)
{
    if (mode == sortMode())
        return;
    QSettings().setValue("cards/sort", mode);
    Q_EMIT sortModeChanged(mode);
    Q_EMIT cardsChanged();
}

QString CardController::viewMode() const
{
    return QSettings().value("cards/view", "list").toString() == "grid" ? QString("grid") : QString("list");
}

void CardController::setViewMode(const QString &mode)
{
    const QString m = mode == "grid" ? QString("grid") : QString("list");
    if (m == viewMode()) return;
    QSettings().setValue("cards/view", m);
    Q_EMIT viewChanged();
}

int CardController::gridColumns() const
{
    const int c = QSettings().value("cards/gridColumns", 2).toInt();
    return (c >= 2 && c <= 4) ? c : 2;
}

void CardController::setGridColumns(int columns)
{
    const int c = (columns >= 2 && columns <= 4) ? columns : 2;
    if (c == gridColumns()) return;
    QSettings().setValue("cards/gridColumns", c);
    Q_EMIT viewChanged();
}

bool CardController::promptAfterUse() const
{
    return QSettings().value("points/promptAfterUse", false).toBool();
}

void CardController::setPromptAfterUse(bool enable)
{
    if (enable == promptAfterUse())
        return;
    QSettings().setValue("points/promptAfterUse", enable);
    Q_EMIT promptAfterUseChanged(enable);
}

qlonglong CardController::favouriteCardId() const
{
    const qlonglong id = QSettings().value("cards/favourite", 0).toLongLong();
    wallet::Card found;
    return id != 0 && m_repository->get(id, &found) ? id : 0;
}

QVariantMap CardController::favouriteCard() const
{
    return card(favouriteCardId());
}

int CardController::cardCount() const
{
    return m_repository->count();
}

bool CardController::isFavourite(const QVariant &id) const
{
    return toId(id) != 0 && toId(id) == favouriteCardId();
}

bool CardController::setFavourite(const QVariant &id)
{
    const qlonglong cardId = toId(id);
    wallet::Card found;
    if (cardId == 0 || !m_repository->get(cardId, &found))
        return false;
    if (cardId == favouriteCardId())
        return true;
    QSettings().setValue("cards/favourite", cardId);
    Q_EMIT cardsChanged();
    return true;
}

void CardController::removeFavourite()
{
    QSettings settings;
    if (!settings.contains("cards/favourite"))
        return;
    settings.remove("cards/favourite");
    Q_EMIT cardsChanged();
}

QVariantList CardController::cards() const
{
    QVariantList result;
    const QString mode = sortMode();
    const qlonglong favouriteId = favouriteCardId();
    wallet::CardSort sort = wallet::SortByName;
    if (mode == "issuer")
        sort = wallet::SortByIssuer;
    else if (mode == "used")
        sort = wallet::SortByMostUsed;
    const std::vector<wallet::Card> all = m_repository->list(sort);
    for (size_t i = 0; i < all.size(); ++i) {
        QVariantMap item = toVariant(all[i]);
        item["isFavourite"] = static_cast<qlonglong>(all[i].id) == favouriteId;
        const QString front = photoPath(QVariant(static_cast<qlonglong>(all[i].id)), "front");
        item["photo"] = front.isEmpty() ? QString() : QString("file://") + front;
        result.append(item);
    }
    return result;
}

QVariantMap CardController::card(const QVariant &id) const
{
    wallet::Card found;
    if (!m_repository->get(toId(id), &found))
        return QVariantMap();
    return toVariant(found);
}

QString CardController::save(const QVariantMap &map)
{
    wallet::Card card = fromVariant(map);
    if (map.value("format").toString() == "auto")
        card.format = wallet::guessBarcodeFormat(card.number);
    if (card.id != 0) {
        // Keep the fields the edit page does not show.
        wallet::Card stored;
        if (!m_repository->get(card.id, &stored))
            return tr("This card no longer exists.");
        stored.name = card.name;
        stored.issuer = card.issuer;
        stored.number = card.number;
        stored.format = card.format;
        stored.colorArgb = card.colorArgb;
        stored.notes = card.notes;
        if (map.contains("website"))
            stored.website = card.website;
        if (map.contains("points"))
            stored.points = card.points;
        card = stored;
    }
    card.number = wallet::normalizeCardNumber(card.number, card.format);

    const std::vector<wallet::ValidationError> errors = wallet::validateCard(card);
    if (!errors.empty())
        return fromStd(errors[0].message);

    bool ok;
    if (card.id == 0)
        ok = m_repository->add(card) != 0;
    else
        ok = m_repository->update(card);
    if (!ok)
        return tr("The card could not be saved.");
    Q_EMIT cardsChanged();
    return QString();
}

bool CardController::remove(const QVariant &id)
{
    const int64_t cardId = toId(id);
    wallet::Card card;
    const bool found = m_repository->get(cardId, &card);
    const std::vector<wallet::PointsTransaction> history =
        found ? m_repository->pointsHistory(cardId) : std::vector<wallet::PointsTransaction>();
    const bool ok = m_repository->remove(cardId);
    if (ok) {
        movePhotos(QString::number(static_cast<qlonglong>(cardId)), "removed");
        m_hasRemoved = found;
        m_removedCard = card;
        m_removedHistory = history;
        m_removedWasFavourite = cardId == favouriteCardId();
        if (m_removedWasFavourite)
            QSettings().remove("cards/favourite");
        Q_EMIT cardsChanged();
    }
    return ok;
}

void CardController::openUrl(const QString &url)
{
    if (!url.startsWith("https://"))
        return;
    bb::system::InvokeManager manager;
    bb::system::InvokeRequest request;
    request.setTarget("sys.browser");
    request.setAction("bb.action.OPEN");
    request.setUri(QUrl(url));
    bb::system::InvokeTargetReply *reply = manager.invoke(request);
    if (reply)
        reply->deleteLater();
}

QString CardController::appVersion() const
{
    return bb::ApplicationInfo().version();
}

QString CardController::removedName() const
{
    return m_hasRemoved ? fromStd(m_removedCard.name) : QString();
}

bool CardController::undoRemove()
{
    if (!m_hasRemoved)
        return false;
    wallet::Card card = m_removedCard;
    card.id = 0;
    const int64_t newId = m_repository->add(card);
    if (newId == 0)
        return false;
    movePhotos("removed", QString::number(static_cast<qlonglong>(newId)));
    if (!m_removedHistory.empty())
        m_repository->restorePointsHistory(newId, m_removedHistory);
    // Unless another card was made the favourite since.
    if (m_removedWasFavourite && favouriteCardId() == 0)
        QSettings().setValue("cards/favourite", static_cast<qlonglong>(newId));
    m_hasRemoved = false;
    m_removedHistory.clear();
    Q_EMIT cardsChanged();
    return true;
}

void CardController::markUsed(const QVariant &id)
{
    wallet::Card card;
    if (!m_repository->get(toId(id), &card))
        return;
    card.useCount += 1;
    m_repository->update(card);
}

QString CardController::photoPath(const QVariant &id, const QString &side) const
{
    const int64_t cardId = toId(id);
    if (cardId == 0 || (side != "front" && side != "back")) return QString();
    const QString path = QDir::homePath() + QString("/photos/%1-%2.jpg").arg(qlonglong(cardId)).arg(side);
    return QFile::exists(path) ? path : QString();
}

bool CardController::setPhoto(const QVariant &id, const QString &side, const QString &sourcePath)
{
    if (!storePhoto(toId(id), side, sourcePath)) return false;
    Q_EMIT cardsChanged();
    return true;
}

bool CardController::storePhoto(int64_t cardId, const QString &side, const QString &sourcePath)
{
    if (cardId == 0 || (side != "front" && side != "back")) return false;
    QString local = sourcePath;
    if (local.startsWith("file://")) local = local.mid(7);
    QFile file(local);
    if (!file.open(QIODevice::ReadOnly)) return false;
    const QImage img = readPhoto(file.readAll(), 1440);
    if (img.isNull()) return false;
    QDir().mkpath(QDir::homePath() + "/photos");
    const QString target = QDir::homePath() + QString("/photos/%1-%2.jpg").arg(qlonglong(cardId)).arg(side);
    return img.save(target, "JPG", 85);
}

void CardController::removePhoto(const QVariant &id, const QString &side)
{
    const QString path = photoPath(id, side);
    if (path.isEmpty()) return;
    QFile::remove(path);
    Q_EMIT cardsChanged();
}

QStringList CardController::formatKeys() const
{
    QStringList keys;
    keys << "auto" << "ean13" << "ean8" << "upca" << "upce" << "code128" << "code39" << "codabar" << "itf" << "qr" << "none";
    return keys;
}

QString CardController::formatLabel(const QString &key) const
{
    if (key == "auto")    return tr("Automatic (from the number)");
    if (key == "ean13")   return tr("EAN-13");
    if (key == "ean8")    return tr("EAN-8");
    if (key == "upca")    return tr("UPC-A");
    if (key == "upce")    return tr("UPC-E");
    if (key == "code128") return tr("Code 128");
    if (key == "code39")  return tr("Code 39");
    if (key == "codabar") return tr("Codabar");
    if (key == "itf")     return tr("ITF (Interleaved 2 of 5)");
    if (key == "qr")      return tr("QR code");
    if (key == "none")    return tr("No barcode (number only)");
    return key;
}

QString CardController::addPoints(const QVariant &id, const QString &delta, const QString &note)
{
    QString text = delta.trimmed();
    if (text.startsWith('+'))
        text = text.mid(1);
    bool ok = false;
    const qlonglong value = text.toLongLong(&ok);
    if (!ok || value == 0)
        return tr("Enter a whole number, e.g. 50 or -20.");

    wallet::PointsTransaction transaction;
    if (!m_repository->addPoints(toId(id), static_cast<int64_t>(value), toStd(note), &transaction))
        return tr("Not enough points for this.");
    Q_EMIT cardsChanged();
    return QString();
}

QVariantList CardController::pointsHistory(const QVariant &id) const
{
    QVariantList result;
    const std::vector<wallet::PointsTransaction> history = m_repository->pointsHistory(toId(id));
    for (size_t i = 0; i < history.size(); ++i) {
        QVariantMap item;
        item["delta"] = static_cast<qlonglong>(history[i].delta);
        item["balanceAfter"] = static_cast<qlonglong>(history[i].balanceAfter);
        item["createdAt"] = static_cast<double>(history[i].createdAt) * 1000.0;
        item["note"] = fromStd(history[i].note);
        result.append(item);
    }
    return result;
}

// "Documents/Wallet10-backup-….json" -> "Documents/Wallet10-backup-…-photos"
static QString backupPhotoDir(const QString &jsonPath)
{
    return jsonPath.left(jsonPath.length() - 5) + "-photos";
}

// Photos are matched to cards by number and barcode type, the same way the import
// recognises a card it already has. Hashed, so the card number is not in the file name.
static QString backupPhotoName(const wallet::Card &card, const char *side)
{
    const std::string key = wallet::barcodeFormatToString(card.format) + "|" + card.number;
    const QByteArray hash = QCryptographicHash::hash(QByteArray(key.data(), static_cast<int>(key.size())),
                                                     QCryptographicHash::Sha1).toHex().left(16);
    return QString::fromLatin1(hash) + "-" + side + ".jpg";
}

int CardController::exportPhotos(const std::vector<wallet::Card> &cards, const QString &dir, int *failed) const
{
    int saved = 0;
    for (size_t i = 0; i < cards.size(); ++i) {
        for (int s = 0; s < 2; ++s) {
            const QString source = photoPath(QVariant(static_cast<qlonglong>(cards[i].id)), kPhotoSides[s]);
            if (source.isEmpty())
                continue;
            QDir().mkpath(dir);
            const QString target = dir + "/" + backupPhotoName(cards[i], kPhotoSides[s]);
            QFile::remove(target); // a second backup in the same minute replaces the first
            if (QFile::copy(source, target))
                ++saved;
            else
                ++*failed;
        }
    }
    return saved;
}

// Only fills in missing photos; a photo the card already has is kept.
int CardController::importPhotos(int64_t cardId, const wallet::Card &card, const QString &dir)
{
    int restored = 0;
    for (int s = 0; s < 2; ++s) {
        const QVariant id(static_cast<qlonglong>(cardId));
        const QString source = dir + "/" + backupPhotoName(card, kPhotoSides[s]);
        if (QFile::exists(source) && photoPath(id, kPhotoSides[s]).isEmpty()
            && storePhoto(cardId, kPhotoSides[s], source))
            ++restored;
    }
    return restored;
}

QVariantMap CardController::exportBackup()
{
    QVariantMap result;
    result["ok"] = false;

    // BB10 apps see the shared storage as ./shared (needs access_shared).
    QDir dir(QDir::currentPath() + "/shared/documents");
    if (!dir.exists() && !QDir().mkpath(dir.absolutePath())) {
        result["message"] = tr("The Documents folder is not accessible.");
        return result;
    }

    const std::vector<wallet::Card> all = m_repository->list(wallet::SortByName);
    std::vector<std::vector<wallet::PointsTransaction> > histories;
    histories.reserve(all.size());
    for (size_t i = 0; i < all.size(); ++i)
        histories.push_back(m_repository->pointsHistory(all[i].id));
    const std::string json = wallet::writeBackup(all, histories, m_clock.nowUnixSeconds());

    const QString name = QString("Wallet10-backup-%1.json")
        .arg(QDateTime::currentDateTime().toString("yyyyMMdd-HHmm"));
    const QString path = dir.absoluteFilePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        result["message"] = tr("Could not write %1.").arg(path);
        return result;
    }
    const qint64 written = file.write(json.data(), static_cast<qint64>(json.size()));
    file.close();
    if (written != static_cast<qint64>(json.size())) {
        result["message"] = tr("Could not write %1.").arg(path);
        return result;
    }

    int photosFailed = 0;
    const int photos = exportPhotos(all, backupPhotoDir(path), &photosFailed);

    result["ok"] = true;
    result["path"] = path;
    QString message = tr("%n card(s) saved to Documents/%1", "", static_cast<int>(all.size())).arg(name);
    if (photos > 0)
        message += ". " + tr("Card photos saved: %1 (keep the \"-photos\" folder next to the file).").arg(photos);
    if (photosFailed > 0)
        message += " " + tr("Photos that could not be saved: %1").arg(photosFailed);
    result["message"] = message;
    return result;
}

QVariantMap CardController::importFile(const QString &path)
{
    QVariantMap result;
    result["ok"] = false;

    QString localPath = path;
    if (localPath.startsWith("file://"))
        localPath = localPath.mid(7);
    QFile file(localPath);
    if (!file.open(QIODevice::ReadOnly)) {
        result["message"] = tr("Could not open %1.").arg(QFileInfo(localPath).fileName());
        return result;
    }
    const QByteArray bytes = file.readAll();
    file.close();
    const std::string content(bytes.constData(), static_cast<size_t>(bytes.size()));

    std::vector<wallet::Card> incoming;
    std::vector<std::vector<wallet::PointsTransaction> > histories;
    size_t warnings = 0;
    QString photoDir;
    if (localPath.endsWith(".csv", Qt::CaseInsensitive)) {
        const wallet::CatimaImportResult imported = wallet::importCatimaCsv(content);
        incoming = imported.cards;
        warnings = imported.warnings.size();
    } else {
        const wallet::BackupReadResult backup = wallet::readBackup(content);
        if (!backup.ok) {
            result["message"] = tr("Not a Wallet10 backup: %1").arg(fromStd(backup.error));
            return result;
        }
        incoming = backup.cards;
        histories = backup.pointsHistories;
        warnings = backup.warnings.size();
        if (localPath.endsWith(".json", Qt::CaseInsensitive))
            photoDir = backupPhotoDir(localPath);
    }

    const std::vector<wallet::Card> existing = m_repository->list(wallet::SortByName);
    int added = 0;
    int skipped = 0;
    int invalid = 0;
    int historyFailed = 0;
    int photos = 0;
    for (size_t i = 0; i < incoming.size(); ++i) {
        wallet::Card card = incoming[i];
        card.id = 0;
        int64_t existingId = 0;
        for (size_t j = 0; j < existing.size() && existingId == 0; ++j)
            if (existing[j].number == card.number && existing[j].format == card.format)
                existingId = existing[j].id;
        if (existingId != 0) {
            if (!photoDir.isEmpty())
                photos += importPhotos(existingId, card, photoDir);
            ++skipped;
            continue;
        }
        if (!wallet::validateCard(card).empty()) {
            ++invalid;
            continue;
        }
        const int64_t newId = m_repository->add(card);
        if (newId == 0) {
            ++invalid;
            continue;
        }
        ++added;
        if (!photoDir.isEmpty())
            photos += importPhotos(newId, card, photoDir);
        if (i < histories.size() && !histories[i].empty()
            && !m_repository->restorePointsHistory(newId, histories[i]))
            ++historyFailed;
    }
    if (added > 0 || photos > 0)
        Q_EMIT cardsChanged();

    QString message = tr("%n card(s) imported", "", added);
    if (skipped > 0)
        message += ", " + tr("%n already present", "", skipped);
    if (invalid > 0)
        message += ", " + tr("%n could not be imported", "", invalid);
    if (historyFailed > 0)
        message += ", " + tr("points history missing for %n card(s)", "", historyFailed);
    if (photos > 0)
        message += ", " + tr("photos restored: %1").arg(photos);
    if (warnings > 0)
        message += ", " + tr("%n warning(s)", "", static_cast<int>(warnings));
    result["ok"] = true;
    result["message"] = message + ".";
    return result;
}

QVariantMap CardController::toVariant(const wallet::Card &card)
{
    QVariantMap map;
    map["id"] = static_cast<qlonglong>(card.id);
    map["name"] = fromStd(card.name);
    map["issuer"] = fromStd(card.issuer);
    map["number"] = fromStd(card.number);
    map["format"] = fromStd(wallet::barcodeFormatToString(card.format));
    map["colorHex"] = colorToHex(card.colorArgb);
    map["points"] = static_cast<qlonglong>(card.points);
    map["notes"] = fromStd(card.notes);
    map["website"] = fromStd(card.website);
    map["useCount"] = card.useCount;
    return map;
}

wallet::Card CardController::fromVariant(const QVariantMap &map)
{
    wallet::Card card;
    card.id = toId(map.value("id"));
    card.name = toStd(map.value("name").toString());
    card.issuer = toStd(map.value("issuer").toString());
    card.number = toStd(map.value("number").toString());
    card.format = wallet::barcodeFormatFromString(toStd(map.value("format").toString()));
    card.colorArgb = hexToColor(map.value("colorHex").toString(), card.colorArgb);
    card.points = static_cast<int64_t>(map.value("points").toLongLong());
    card.notes = toStd(map.value("notes").toString());
    card.website = toStd(map.value("website").toString());
    return card;
}
