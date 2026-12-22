#include "ui/softglass_artwork.h"

#include <algorithm>

#include "ui/painter.h"
#include "ui/path.h"
#include "ui/softglass_palette.h"
#include "ui/theme.h"

namespace nord::ui {

SizeF SoftGlassArtwork::sizeHint() const
{
    return {640., 220.};
}

double SoftGlassArtwork::heightForWidth(double width) const
{
    return std::clamp(width * .34, 120., 240.);
}

void SoftGlassArtwork::paint(Painter& painter)
{
    const auto bounds = localRect();

    if (bounds.width < 2. || bounds.height < 2.)
        return;

    const auto& theme = Theme::current();

    const auto colors = softGlassColors(
        theme.palette.value_or(SoftGlassPalette::Boreal),
        theme.darkMode);

    const double scale = std::min(
        bounds.width / 640.,
        bounds.height / 220.);

    const double ox = (bounds.width - 640. * scale) / 2.;
    const double oy = (bounds.height - 220. * scale) / 2.;

    const auto point = [&](double x, double y) -> PointF {
        return {ox + x * scale, oy + y * scale};
    };

    painter.save();
    painter.clip(bounds);

    // Diffuse shadow beneath the sculpture.
    const auto ground = point(100., 185.);

    painter.drawShadow(
        {ground.x, ground.y, 440. * scale, 16. * scale},
        8. * scale,
        12. * scale,
        colors.shadow.withAlpha(.32));

    const auto mountain = [&](
        double x,
        double y,
        double width,
        double height,
        Color pigment,
        double opacity)
    {
        const auto p = [&](double u, double v) {
            return point(
                x + u * width,
                y + v * height);
        };

        Path face;

        face.moveTo(p(0., .88));
        face.cubicTo(
            p(.10, .68),
            p(.30, .22),
            p(.43, .07));

        face.quadTo(p(.48, -.02), p(.54, .08));

        face.cubicTo(
            p(.68, .30),
            p(.87, .66),
            p(1., .88));

        face.quadTo(p(1.02, 1.), p(.91, 1.));
        face.lineTo(p(.09, 1.));
        face.quadTo(p(-.02, 1.), p(0., .88));
        face.close();

        // Offset optical body suggests physical thickness.
        const auto depth = face.translated(
            7. * scale,
            9. * scale);

        painter.fillPath(
            depth,
            colors.shadow.withAlpha(.42));

        painter.strokePath(
            depth,
            colors.rim.withAlpha(.18),
            1. * scale);

        // Pigmentation suspended inside the glass body.
        painter.fillPath(
            face,
            LinearGradient{
                p(.12, 0.),
                p(.82, 1.),
                {
                    {0., colors.rim.withAlpha(.82)},
                    {.26, pigment.withAlpha(opacity)},
                    {.68, pigment.withAlpha(opacity * .72)},
                    {1., colors.navigation.withAlpha(.90)}
                }
            });

        // Polished perimeter.
        painter.strokePath(
            face,
            colors.rim.withAlpha(.48),
            1.5 * scale);

        // Engraved inner ridge.
        Path ridge;
        ridge.moveTo(p(.14, .86));
        ridge.quadTo(p(.32, .43), p(.47, .18));
        ridge.quadTo(p(.50, .12), p(.55, .23));
        ridge.lineTo(p(.85, .83));

        painter.strokePath(
            ridge,
            colors.rim.withAlpha(.28),
            1.2 * scale);

        // Specular reflection along the upper shoulder.
        Path reflection;
        reflection.moveTo(p(.18, .65));
        reflection.quadTo(p(.34, .28), p(.45, .12));

        painter.strokePath(
            reflection,
            colors.rim.withAlpha(.75),
            2. * scale);
    };

    // Distant, middle and foreground optical layers.
    mountain(175., 12., 360., 168.,
             colors.atmosphere, .72);

    mountain(70., 47., 310., 142.,
             colors.pigment, .86);

    mountain(280., 66., 290., 127.,
             colors.accent, .76);

    mountain(158., 92., 330., 108.,
             colors.emission, .82);

    painter.restore();
}

} // namespace nord::ui
