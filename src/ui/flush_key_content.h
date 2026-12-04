// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <algorithm>
#include <cmath>

#include "include/core/SkCanvas.h"
#include "include/core/SkMatrix.h"
#include "ui/painter.h"

namespace nord::ui {

inline double flushKeyTravel(const RectF& face)
{
    return std::min(
        4.75, std::max(0., face.height * .18));
}

inline void applyFlushKeyPivot(
    Painter& painter,
    const RectF& face)
{
    if (face.height <= 0. || face.width <= 0.)
        return;

    const auto rect = painter.deviceRect(face);

    if (rect.height <= 0)
        return;

    const double hingeX =
        rect.x + rect.width / 2.;

    const double hingeY = rect.y;

    const double heightRatio =
        1. - flushKeyTravel(face) / face.height;

    // The lower edge recedes into the housing.
    // The upper edge remains anchored.
    constexpr double perspective = .035;

    SkMatrix matrix;

    matrix.setAll(
        1., 0., 0.,
        0., heightRatio * (1. + perspective), 0.,
        0., perspective / rect.height, 1.);

    auto* canvas = painter.canvas();

    canvas->translate(hingeX, hingeY);
    canvas->concat(matrix);
    canvas->translate(-hingeX, -hingeY);
}

template<typename Base>
class FlushKeyContent final : public Base
{
public:
    using Base::Base;

    void setKeyFace(
        const RectF& parentFace,
        bool pivoted,
        bool readable = false)
    {
        face_ = parentFace;
        pivoted_ = pivoted;
        readable_ = readable;
        this->requestPaint();
    }

protected:
    void paint(Painter& painter) override
    {
        if (!pivoted_) {
            Base::paint(painter);
            return;
        }

        const auto geometry = this->geometry();

        // Express the parent's key face in this
        // child's local coordinate system.
        const RectF face{
            face_.x - geometry.x,
            face_.y - geometry.y,
            face_.width,
            face_.height
        };

        auto* canvas = painter.canvas();

        canvas->save();

        if (readable_ && face.height > 0.) {
            const auto key = painter.deviceRect(face);
            const auto content =
                painter.deviceRect(this->localRect());

            if (key.height > 0) {
                const double center =
                    content.y + content.height / 2.;

                const double y = center - key.y;

                const double ratio =
                    1. - flushKeyTravel(face)
                         / face.height;

                constexpr double perspective = .035;

                const double projected =
                    key.y +
                    y * ratio * (1. + perspective) /
                    (1. + perspective * y / key.height);

                // Follow the physical movement.
                // Avoid perspective warping of glyphs.
                canvas->translate(
                    0., std::round(projected - center));

                // Retain only a quarter of the
                // surface's vertical compression.
                canvas->translate(0., center);
                canvas->scale(
                    1., 1. - (1. - ratio) * .25);
                canvas->translate(0., -center);
            }
        } else {
            applyFlushKeyPivot(painter, face);
        }

        Base::paint(painter);

        canvas->restore();
    }

private:
    RectF face_{};
    bool pivoted_ = false;
    bool readable_ = false;
};

} // namespace nord::ui
