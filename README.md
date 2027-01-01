# Wallet10

**Open-source card wallet for BlackBerry 10** (Passport, Classic, Q10, Z30, ...).
Keep every loyalty card on your phone: scan the barcode once, show it at the till, track your points.
It also keeps encrypted copies of your ID documents behind a PIN.

*Not related to the discontinued BlackBerry Wallet app.*

> Bug reports and ideas are welcome in English (Hungarian is fine too) via [Issues](../../issues/new/choose).

> **Status: alpha.** Unsigned development builds run on a **rooted** BlackBerry Passport (OS 10.3.3). Every push to `main` builds a
> `.bar` in CI (artifact `wallet10-dev-bar` on the [Actions](../../actions) page). See the [roadmap](docs/ROADMAP.md).

<p>
  <img src="docs/screenshots/cards.png" width="360" alt="Loyalty cards as coloured tiles">
</p>

## Features

Working now:

- Add, edit and delete cards: name, issuer, card number, barcode type, colour, notes
- Barcode type "Automatic": guessed from the number (EAN-13 / EAN-8 / UPC-A by check digit, else Code 128)
- Scan a card's barcode with the camera (EAN-13, EAN-8, UPC-A, Code 128, Code 39, QR)
- Cards stored locally on the device (SQLite, nothing leaves the phone)
- The card's barcode shown large and high-contrast, sized to the screen with sharp bars
- About page with a Ko-fi support link and QR code
- Barcode types: EAN-13, EAN-8, UPC-A, UPC-E, Code 128, Code 39, Codabar, ITF, QR, or "number only"
- Sort by name, issuer or most used
- Back up all cards to a JSON file in Documents (card photos go in a `-photos` folder next to it) and restore them; import a [Catima](https://catima.app/) CSV export
- Hungarian UI when the phone language is Hungarian
- Points balance and history per card, with an optional prompt after each use
- Photos of the physical card (front and back), shown as the tile picture in grid view
- List or grid view (2-4 columns), a quick-barcode action for a favourite card, and an Active Frame
- ID documents (ID card, passport, driving licence, student card, ...): front and back photos, number and expiry date, encrypted with a PIN
  ([how it works and its limits](docs/adr/0003-encrypted-documents.md)). They are not part of the JSON backup but have an encrypted one of their own, with its own password. They do not replace the originals
- *Remind me in Calendar* on a document puts its title and expiry date into the phone's Calendar, 30 days ahead; you save the event yourself
- Keys: Q quick barcode, C add, D documents, T top, B bottom; E edits a document, L locks the documents

Planned:

- Custom logos on cards
- Optional preset programs per region (community maintained)

Magnetic-stripe-only cards cannot be supported – there is no way to emulate a stripe from a phone.

## Requirements

- BlackBerry 10 device with OS **10.3** or newer
- **A rooted device** (for now): current builds are unsigned development `.bar` files. BlackBerry's signing and
  debug-token servers are gone, so a stock (non-rooted) phone will refuse to install them.
- Development mode enabled for sideloading

## Install

No signed release yet. Development builds: download the `wallet10-dev-bar` artifact of the latest `main` run on the
[Actions](../../actions) page and sideload it to a device in development mode (e.g. `blackberry-deploy`, Sachesi,
or any dev-mode sideload tool). Development builds are unsigned, so **the phone must be rooted** to accept them.
Wallet10 has been tested on a Passport rooted with the community AutoRoot tool; rooting is at your own risk.

## Build

The repository has two parts:

| Part | Path | Build | Runs on |
|---|---|---|---|
| Core logic (cards, barcode encoders, validation, backup format) | `core/` | CMake, any C++11 compiler | Desktop (CI) and BB10 |
| BB10 app (Cascades QML UI, camera, SQLite) | `app/` | BlackBerry 10 Native SDK 10.3 (Momentics / qmake) | BB10 only |

### Core + tests (Linux / macOS / Windows)

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

### Encrypted documents tests

`bash tests/vault/run.sh` (fetches Mbed TLS on first use).

### BB10 app

See [docs/DEV_SETUP.md](docs/DEV_SETUP.md) and [app/README.md](app/README.md). You need the BlackBerry 10 Native SDK (API level 10.3.1.995) (Momentics IDE or command line tools) and a device in development mode.

## Documentation

- [Architecture](docs/ARCHITECTURE.md)
- [Roadmap and milestones](docs/ROADMAP.md)
- [Testing strategy](docs/TESTING.md)
- [Developer setup (BB10 SDK)](docs/DEV_SETUP.md)
- [Related projects and reuse](docs/RELATED_PROJECTS.md)
- [Architecture decision records](docs/adr/)
- [Contributing](CONTRIBUTING.md)

## Reporting bugs

Use [Issues → New issue](../../issues/new/choose) and pick the bug report template. Please include your device model and OS version (Settings → About).

## Credits

Inspired by the BlackBerry 10 era loyalty card apps. Wallet10 is an independent project with its own code and design;
it is not affiliated with any app, retailer or loyalty program. Program names and logos belong to their owners.

## Support

If you enjoy using Wallet10 and would like to support its development, you can [buy me a coffee on Ko-fi](https://ko-fi.com/akosjuhaszme). Thank you!

## License

[MIT](LICENSE). Third-party code: [doctest](https://github.com/doctest/doctest) (MIT, tests only), [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) (Apache-2.0, fetched at build time).

## Feedback

Swipe down from the top > *About* > *Bug report / feedback* is a short form that opens the phone's mail composer with your text and the app and phone version filled in. Nothing is sent until you press Send. You can also use the [form on GitHub](https://github.com/akosjuhaszme/wallet10/issues/new/choose).
