// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QFont>
#include <QtGlobal>

namespace fontutil {

// dst gets src's size times factor. Fonts may be sized in pixels (Android): then
// pointSizeF() is -1 and must not be multiplied.
inline void copySize(QFont &dst, const QFont &src, double factor, double minPoints = 0)
{
    if (src.pointSizeF() > 0)
        dst.setPointSizeF(qMax(minPoints, src.pointSizeF() * factor));
    else if (src.pixelSize() > 0)
        dst.setPixelSize(qMax(1, qRound(src.pixelSize() * factor)));
}

inline void scale(QFont &f, double factor, double minPoints = 0)
{
    copySize(f, f, factor, minPoints);
}

} // namespace fontutil
