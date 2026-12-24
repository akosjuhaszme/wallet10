// SPDX-License-Identifier: MIT
// Bridge between the QML pages and the core CardRepository port.
#ifndef WALLET10_CARDCONTROLLER_H
#define WALLET10_CARDCONTROLLER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

#include "wallet/Card.h"
#include "wallet/PointsTransaction.h"

#include <vector>

namespace wallet { class CardRepository; class Clock; }

// Exposed to QML as "_cards". Cards travel as QVariantMaps with the keys
// id, name, issuer, number, format (string, e.g. "ean13"), colorHex ("#RRGGBB"),
// points, notes, website, useCount.
class CardController : public QObject
{
    Q_OBJECT
public:
    CardController(wallet::CardRepository *repository, const wallet::Clock &clock,
                   QObject *parent = 0);

    // All cards in the current sort order.
    Q_INVOKABLE QVariantList cards() const;
    // "name" (default), "issuer" or "used"; persisted in QSettings.
    Q_PROPERTY(QString sortMode READ sortMode WRITE setSortMode NOTIFY sortModeChanged)
    Q_PROPERTY(QString viewMode READ viewMode WRITE setViewMode NOTIFY viewChanged)
    Q_PROPERTY(int gridColumns READ gridColumns WRITE setGridColumns NOTIFY viewChanged)
    // Name of the last deleted card while undoRemove() can bring it back, otherwise "".
    Q_PROPERTY(QString removedName READ removedName NOTIFY cardsChanged)
    Q_PROPERTY(bool promptAfterUse READ promptAfterUse WRITE setPromptAfterUse NOTIFY promptAfterUseChanged)

    QString removedName() const;

    Q_INVOKABLE QString sortMode() const;
    Q_INVOKABLE void setSortMode(const QString &mode);
    Q_INVOKABLE QString viewMode() const;          // "list" (default) or "grid"
    Q_INVOKABLE void setViewMode(const QString &mode);
    Q_INVOKABLE int gridColumns() const;           // 2..4, default 2
    Q_INVOKABLE void setGridColumns(int columns);

    Q_INVOKABLE bool promptAfterUse() const;
    Q_INVOKABLE void setPromptAfterUse(bool enable);

    Q_INVOKABLE qlonglong favouriteCardId() const;
    Q_INVOKABLE QVariantMap favouriteCard() const;
    Q_INVOKABLE int cardCount() const;
    Q_INVOKABLE bool isFavourite(const QVariant &id) const;
    Q_INVOKABLE bool setFavourite(const QVariant &id);
    Q_INVOKABLE void removeFavourite();
    // One card; an empty map if the id is unknown.
    Q_INVOKABLE QVariantMap card(const QVariant &id) const;
    // Validates and stores the card (adds it when id is 0 or missing).
    // Returns an empty string on success, otherwise a message for the user.
    Q_INVOKABLE QString save(const QVariantMap &card);
    Q_INVOKABLE bool remove(const QVariant &id);
    // Re-creates the card removed last (with its points history). Returns false
    // if there is nothing to undo.
    Q_INVOKABLE bool undoRemove();
    // Opens a web address in the system browser.
    Q_INVOKABLE void openUrl(const QString &url);
    // Version from the bar descriptor (e.g. "0.1.0.42").
    Q_INVOKABLE QString appVersion() const;
    // Counts a use (opening the barcode page) for "most used" sorting.
    Q_INVOKABLE void markUsed(const QVariant &id);
    // Card photos, side = "front" | "back". Stored as JPEG in <home>/photos/<id>-<side>.jpg.
    // photoPath returns "" when there is none.
    Q_INVOKABLE QString photoPath(const QVariant &id, const QString &side) const;
    // Copies and downsizes (max 1440 px) the picked image. Returns false on failure.
    Q_INVOKABLE bool setPhoto(const QVariant &id, const QString &side, const QString &sourcePath);
    Q_INVOKABLE void removePhoto(const QVariant &id, const QString &side);
    // Format keys and their labels, in the order shown in the format picker.
    Q_INVOKABLE QStringList formatKeys() const;
    Q_INVOKABLE QString formatLabel(const QString &key) const;

    // Adds (positive) or redeems (negative) points. Returns "" or an error message.
    Q_INVOKABLE QString addPoints(const QVariant &id, const QString &delta, const QString &note);
    // Newest first: { delta, balanceAfter, createdAt (ms, for QML Date), note }.
    Q_INVOKABLE QVariantList pointsHistory(const QVariant &id) const;

    // Writes all cards to a JSON backup in the shared Documents folder.
    // Returns { ok: bool, message: QString, path: QString }.
    Q_INVOKABLE QVariantMap exportBackup();
    // Imports a Wallet10 JSON backup or a Catima CSV export (by extension).
    // Cards already present (same number and barcode type) are skipped.
    // Returns { ok: bool, message: QString }.
    Q_INVOKABLE QVariantMap importFile(const QString &path);

    static QVariantMap toVariant(const wallet::Card &card);
    static wallet::Card fromVariant(const QVariantMap &map);

Q_SIGNALS:
    void cardsChanged();
    void sortModeChanged(QString mode);
    void viewChanged();
    void promptAfterUseChanged(bool enabled);

private:
    bool storePhoto(int64_t cardId, const QString &side, const QString &sourcePath);
    int exportPhotos(const std::vector<wallet::Card> &cards, const QString &dir, int *failed) const;
    int importPhotos(int64_t cardId, const wallet::Card &card, const QString &dir);

    wallet::CardRepository *m_repository;
    const wallet::Clock &m_clock;
    bool m_hasRemoved;
    bool m_removedWasFavourite;
    wallet::Card m_removedCard;
    std::vector<wallet::PointsTransaction> m_removedHistory;
};

#endif // WALLET10_CARDCONTROLLER_H
