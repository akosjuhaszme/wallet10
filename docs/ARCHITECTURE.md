# Architecture

Status: draft v0.1 (2026-12-05). Owner: @akosjuhaszme. Decisions are recorded as ADRs in [`docs/adr/`](adr/).

## Goals and constraints

| | |
|---|---|
| Target | BlackBerry 10 OS 10.3.x, primarily the Passport (1440×1440, physical keyboard); must also work on Classic/Q10 (720×720) and Z10/Z30 (portrait). |
| Toolchain | BlackBerry 10 Native SDK 10.3 (qcc / **GCC 4.8**, **Qt 4.8**, Cascades). No official updates since 2018 – see [ADR-0002](adr/0002-portable-cxx11-core.md). |
| Privacy | All data stays on the device. No network access required; no analytics. |
| Maintainability | Most logic must be testable without a BB10 device, so it can be built in CI and worked on by contributors (and coding agents) without the SDK. |

## Overview (ports & adapters)

```
┌─────────────────────────── app/ (BB10 only, qmake) ───────────────────────────┐
│  QML pages (Cascades)                                                         │
│    CardListPage · CardDetailPage · BarcodePage · EditCardPage · ScanPage      │
│                 ▲ properties / signals / Q_INVOKABLE                          │
│  C++ glue (QObject)                                                           │
│    ApplicationUI ─ CardListModel (bb::cascades::DataModel)                    │
│                  ─ CardController (add/edit/delete, points)                   │
│                  ─ BarcodeImageProvider (BarcodeMatrix → bb::ImageData)       │
│  Adapters                                                                     │
│    SqlCardRepository (QtSql / SQLite)  ·  Camera + BarcodeDetector (scanner)  │
└───────────────────────────────┬───────────────────────────────────────────────┘
                                │ uses (no Qt types cross this line)
┌───────────────────────────────▼───── core/ (portable C++11, CMake + core.pri) ┐
│  Domain:      Card, BarcodeFormat, PointsTransaction                          │
│  Validation:  CardValidator (required fields, per-format checks, check digits)│
│  Encoders:    Ean13Encoder/Ean8/UpcA, Code128Encoder, Code39Encoder,          │
│               QrEncoder (vendored Nayuki qrcodegen C library) → BarcodeMatrix │
│  Ports:       CardRepository (interface) + InMemoryCardRepository (tests)     │
│  Backup:      BackupWriter / BackupReader (versioned JSON)                    │
└───────────────────────────────────────────────────────────────────────────────┘
```

### Why this split

- The BB10 SDK can only be installed on a developer machine and is not available in CI. Keeping the core free of Qt and BB10 APIs means
  barcode encoding, validation and the backup format – the parts where bugs silently produce an unscannable barcode or lost data –
  are covered by fast unit tests on every pull request.
- The same core sources are compiled into the app through `core/core.pri`, so there is exactly one implementation.

## Core module

- **Language level:** C++11 language features as supported by GCC 4.8, with standard-library facilities limited to C++03. No exceptions or RTTI; no `<array>`, `<unordered_map>`, `<unordered_set>`, smart pointers other than `std::auto_ptr`, `std::to_string`, `<thread>`, or `<regex>`.
- **Strings:** `std::string`, UTF-8. Conversion to `QString` happens only in `app/`.
- **`BarcodeMatrix`:** the output of every encoder – a width × height grid of booleans (1-D barcodes have height 1) plus the recommended quiet zone in modules. Rendering is the app's job, so encoders stay pure and easy to test against known reference patterns.
- **`CardRepository`:** abstract interface (`list`, `get`, `add`, `update`, `remove`, `count`, points balance changes/history). `InMemoryCardRepository` backs unit tests; `SqlCardRepository` in `app/` is the real implementation.
- **Backup format:** a single UTF-8 JSON file `{ "format": "bb-wallet-backup", "version": 1, "cards": [...] }`. Versioned from day one so old backups stay restorable. Each card may carry an optional `"pointsHistory": [{ "delta", "balanceAfter", "createdAt", "note" }]` array (newest first); readers ignore unknown keys, so this addition kept version 1.

## App module (BB10)

- **UI:** Cascades QML, `NavigationPane` root. Pages: card list (later grid), card detail, full-screen barcode, add/edit card, scan.
- **Barcode display:** C++ renders a `BarcodeMatrix` into a `bb::ImageData` (white background, black modules, integer pixel scale, quiet zone) and hands it to an `ImageView`. Integer scaling keeps bar edges sharp, which matters for laser scanners.
- **Scanning (M2):** `bb::cascades::multimedia::Camera` + `BarcodeDetector` (Cascades 10.2+). The detected format is mapped to `wallet::BarcodeFormat`. Requires the `use_camera` permission in `bar-descriptor.xml`.
- **Storage:** SQLite database in the app's `data/` directory via QtSql. Schema is versioned with `PRAGMA user_version` and migrated forward on start-up.
- **Active Frame / invocation (later):** cover showing the most-used card; "Quick barcode" action.

## Data model (SQLite, schema v2)

```sql
CREATE TABLE cards (
  id          INTEGER PRIMARY KEY AUTOINCREMENT,
  kind        INTEGER NOT NULL DEFAULT 1, -- 1 = loyalty card
  name        TEXT NOT NULL,
  issuer      TEXT NOT NULL DEFAULT '',
  number      TEXT NOT NULL,
  format      INTEGER NOT NULL,        -- wallet::BarcodeFormat value
  color_argb  INTEGER NOT NULL,
  points      INTEGER NOT NULL DEFAULT 0,
  website     TEXT NOT NULL DEFAULT '',
  notes       TEXT NOT NULL DEFAULT '',
  logo_path   TEXT,                    -- M3
  photo_front TEXT, photo_back TEXT,   -- M3
  sort_order  INTEGER NOT NULL DEFAULT 0,
  use_count   INTEGER NOT NULL DEFAULT 0,
  created_at  INTEGER NOT NULL,
  updated_at  INTEGER NOT NULL
);
CREATE TABLE points_transactions (
  id         INTEGER PRIMARY KEY AUTOINCREMENT,
  card_id    INTEGER NOT NULL REFERENCES cards(id) ON DELETE CASCADE,
  delta      INTEGER NOT NULL,
  balance_after INTEGER NOT NULL,
  created_at INTEGER NOT NULL,
  note       TEXT NOT NULL DEFAULT ''
);
CREATE INDEX points_transactions_card_id_idx ON points_transactions(card_id);
```

## Assumptions (to be confirmed)

1. Development happens with Momentics 2.1.2 + API level 10.3.1.995 (the newest still available, see docs/DEV_SETUP.md) on a Windows PC, and `.bar` files are sideloaded to the rooted Passport in development mode. BerryCore / on-device builds are not used.
2. Signing: debug tokens for development. Public releases need a signing setup that still works after BlackBerry shut down its signing servers – to be investigated in M4 (tracked as an issue).
3. Cascades `BarcodeDetector` works on 10.3.3 for EAN/UPC/Code128/QR. To be verified on the device in M2.
4. QR encoding uses the vendored Nayuki *QR Code generator* C library (MIT, C99).
5. English UI first, Hungarian translation (Qt `.ts`) in M3.

## Extensibility: wallet items

The app is a general wallet. M1–M4 only implement **loyalty cards**, but the model keeps a `kind` column so more item kinds can be added without a migration of existing data:

| kind | Item | Milestone |
|---|---|---|
| 1 | Loyalty card (barcode) | M1 |
| 2 | Identity document copy (encrypted) | M5 |

Documents live in encrypted files outside the card database (`DocumentStore`, `PinVault`) and never use the unencrypted card code paths. See [ADR-0003](adr/0003-encrypted-documents.md).

## Out of scope

Magnetic stripe cards, NFC card emulation, payment cards, cloud sync, accounts, in-app purchases (everything is free and open source).
