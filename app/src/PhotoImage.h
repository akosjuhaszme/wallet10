// SPDX-License-Identifier: MIT
#ifndef PHOTOIMAGE_H
#define PHOTOIMAGE_H

#include <QByteArray>
#include <QtGui/QImage>

// Reads a picture, shrinks it so that no side is longer than maxSide, and turns it
// upright by its EXIF orientation (Qt 4 ignores that, so camera pictures would lie on
// their side). A null image when it cannot be read.
QImage readPhoto(const QByteArray &bytes, int maxSide);

#endif
