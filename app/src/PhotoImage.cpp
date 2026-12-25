// SPDX-License-Identifier: MIT
#include "PhotoImage.h"

#include "wallet/Document.h"

#include <QtGui/QTransform>

namespace {

QImage upright(const QImage &image, int exifOrientation)
{
    QTransform turn;
    switch (exifOrientation) {
    case 2: return image.mirrored(true, false);
    case 3: turn.rotate(180); break;
    case 4: return image.mirrored(false, true);
    case 5: turn.rotate(90); return image.mirrored(false, true).transformed(turn);
    case 6: turn.rotate(90); break;
    case 7: turn.rotate(90); return image.mirrored(true, false).transformed(turn);
    case 8: turn.rotate(270); break;
    default: return image;
    }
    return image.transformed(turn);
}

} // namespace

QImage readPhoto(const QByteArray &bytes, int maxSide)
{
    QImage image = QImage::fromData(bytes);
    if (image.isNull())
        return image;
    if (image.width() > maxSide || image.height() > maxSide)
        image = image.scaled(maxSide, maxSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return upright(image, wallet::jpegOrientation(
        reinterpret_cast<const unsigned char *>(bytes.constData()), static_cast<size_t>(bytes.size())));
}
