// SPDX-License-Identifier: MIT
// Bridge between the QML pages and the encrypted DocumentStore.
#ifndef WALLET10_DOCUMENTCONTROLLER_H
#define WALLET10_DOCUMENTCONTROLLER_H

#include "DocumentStore.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

class PinJob;
namespace bb { namespace system { class InvokeManager; } }

// Exposed to QML as "_docs". Documents travel as QVariantMaps with the keys id, type, title,
// number, holder, issuer, expiry ("YYYY-MM-DD" or ""), notes, plus read-only typeLabel,
// expiryText, expiryState ("none", "ok", "soon", "passed"), hasFront, hasBack.
class DocumentController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool hasVault READ hasVault NOTIFY stateChanged)
    Q_PROPERTY(bool unlocked READ unlocked NOTIFY stateChanged)
    // A PIN is being checked or set (takes about a second, on its own thread).
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    // Title of the last deleted document while undoRemove() can bring it back, otherwise "".
    Q_PROPERTY(QString removedTitle READ removedTitle NOTIFY documentsChanged)
    // Minutes the documents stay open after leaving the app; 0 = lock at once.
    Q_PROPERTY(int lockMinutes READ lockMinutes WRITE setLockMinutes NOTIFY lockMinutesChanged)
public:
    explicit DocumentController(QObject *parent = 0);
    virtual ~DocumentController();

    bool hasVault() const { return m_store.hasVault(); }
    bool unlocked() const { return m_store.isOpen(); }
    bool busy() const { return m_job != 0; }
    QString removedTitle() const;
    int lockMinutes() const;
    void setLockMinutes(int minutes);

    // These return "" when the work has started, otherwise a message for the user.
    // The outcome arrives with pinFinished.
    Q_INVOKABLE QString createPin(const QString &pin, const QString &repeated);
    Q_INVOKABLE QString unlock(const QString &pin);
    Q_INVOKABLE QString changePin(const QString &oldPin, const QString &pin, const QString &repeated);
    Q_INVOKABLE void lock();
    // Deletes every document and the PIN.
    Q_INVOKABLE bool resetAll();

    Q_INVOKABLE QVariantList documents() const;
    Q_INVOKABLE QVariantMap document(const QString &id) const;
    // Returns { error: "" or message, id: QString }.
    Q_INVOKABLE QVariantMap save(const QVariantMap &document);
    Q_INVOKABLE bool remove(const QString &id);
    // Possible for 24 hours, until another document is deleted.
    Q_INVOKABLE bool undoRemove();

    // The decrypted picture for ImageView.image; it is never written to disk.
    Q_INVOKABLE QVariant photo(const QString &id, bool front) const;
    // Takes in a picture (max 2048 px). With deleteSource the plain file is removed, also on
    // failure. Returns "" or a message.
    Q_INVOKABLE QString importPhoto(const QString &id, bool front, const QString &path, bool deleteSource);
    Q_INVOKABLE bool rotatePhoto(const QString &id, bool front);
    Q_INVOKABLE bool removePhoto(const QString &id, bool front);
    // Private folder where the camera page lets the camera save its picture.
    Q_INVOKABLE QString captureFolder();

    // When the reminder would be: 30 days before the expiry, or the expiry itself if that is
    // closer. "" when there is no expiry date or it has passed.
    Q_INVOKABLE QString reminderDay(const QString &id) const;
    // Hands an event (title and expiry date, nothing else) to the phone's Calendar, where the
    // user saves it. Returns "" or a message; calendarFailed may follow.
    Q_INVOKABLE QString remindInCalendar(const QString &id);

    Q_INVOKABLE QStringList typeKeys() const;
    Q_INVOKABLE QString typeLabel(const QString &key) const;

Q_SIGNALS:
    void stateChanged();
    void documentsChanged();
    void lockMinutesChanged();
    // The documents were locked while open.
    void locked();
    // error is "" on success.
    void pinFinished(const QString &error);
    void calendarFailed(const QString &message);

private Q_SLOTS:
    void onJobFinished();
    void onCovered();
    void onUncovered();
    void onAsleep();
    void onAwake();
    void onAwayTimeout();
    void onCalendarAnswered();

private:
    QString checkNewPin(const QString &pin, const QString &repeated) const;
    int blockedSeconds() const;
    void noteFailure();
    void clearFailures();
    void start(PinJob *job);
    void presenceChanged();
    void clearCaptures() const;
    QVariantMap toVariant(const wallet::Document &document) const;

    DocumentStore m_store;
    PinJob *m_job;
    bb::system::InvokeManager *m_invoke;
    QTimer m_awayTimer;
    bool m_covered;   // minimised or behind another app
    bool m_asleep;    // screen off
    uint m_awaySince; // 0 while the app is in front
};

#endif // WALLET10_DOCUMENTCONTROLLER_H
