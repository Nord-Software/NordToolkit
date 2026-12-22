#include "ui/softglass_artwork.h"

#include <algorithm>
#include <cmath>
#include <random>

#include "ui/painter.h"
#include "ui/path.h"
#include "ui/softglass_palette.h"
#include "ui/softglass_optics.h"
#include "ui/theme.h"

namespace nord::ui {

SoftGlassArtwork::SoftGlassArtwork()
    : m_materialSeed(std::random_device{}())
{
}

void SoftGlassArtwork::setMaterialDensity(double density)
{
    if (!std::isfinite(density))
        return;

    density = std::clamp(density, 0., 1.);

    if (density == m_density)
        return;

    m_density = density;
    requestPaint();
}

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

    const SoftGlassOptics optics{
        .density = m_density,
        .absorption = 2.4,
        .scattering = .65
    };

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
            colors.shadow.withAlpha(.04 + .22 * m_density));

        painter.strokePath(
            depth,
            colors.rim.withAlpha(.18),
            1. * scale);

        // Pigmented gelatin body.
        // Light penetrates the thin shoulders and is
        // absorbed more strongly through the central mass.
        painter.fillPath(
            face,
            LinearGradient{
                p(.20, 0.),
                p(.72, 1.),
                {
                    {0., optics.pigmentAtThickness(
                        pigment, .08)},

                    {.20, optics.pigmentAtThickness(
                        pigment, .32 * opacity)},

                    {.48, optics.pigmentAtThickness(
                        pigment, 1.20 * opacity)},

                    {.76, optics.pigmentAtThickness(
                        pigment, 1.65 * opacity)},

                    {1., optics.pigmentAtThickness(
                        pigment, .42 * opacity)}
                }
            });

        // Light diffusing through the upper shoulder.
        const double diffusion =
            optics.diffusion(1.2);

        const double transmitted =
            optics.transmission(.35);

        painter.fillPath(
            face,
            LinearGradient{
                p(.15, 0.),
                p(.80, .85),
                {
                    {0., colors.emission.withAlpha(
                        .12 + transmitted * .34)},

                    {.18, colors.atmosphere.withAlpha(
                        .08 + diffusion * .38)},

                    {.48, pigment.withAlpha(
                        diffusion * .24)},

                    {1., pigment.withAlpha(0.)}
                }
            });

        // Internal pigment illuminated from beneath.
        painter.fillPath(
            face,
            LinearGradient{
                p(.50, 1.),
                p(.40, .12),
                {
                    {0., colors.emission.withAlpha(
                        .10 + diffusion * .32)},

                    {.22, pigment.withAlpha(
                        diffusion * .35)},

                    {.62, pigment.withAlpha(
                        diffusion * .08)},

                    {1., pigment.withAlpha(0.)}
                }
            });

        // Naturally trapped air pockets suspended
        // at different depths within the gelatin.
        //
        // Stable seeds prevent bubbles from flickering
        // when the material density or window size changes.
        std::seed_seq materialSeed{
            m_materialSeed,
            static_cast<unsigned int>(x * 137.),
            static_cast<unsigned int>(y * 251.)
        };

        std::mt19937 random(materialSeed);

        std::uniform_real_distribution<double> unit(0., 1.);

        for (int i = 0; i < 24; ++i) {
            const double u = .12 + unit(random) * .76;

            // Keep bubbles inside the mountain silhouette.
            const double shoulder =
                .28 + .72 * std::abs(u - .49) / .49;

            const double v =
                shoulder + unit(random) * (.91 - shoulder);

            const double size = unit(random);
            const double radius =
                (.65 + size * size * 3.8) * scale;

            const double depth = unit(random);

            const double visibility =
                optics.transmission(.15 + depth * .85);

            const double clarity =
                .12 + visibility * .48;

            const auto centre = p(u, v);

            const RectF bubble{
                centre.x - radius,
                centre.y - radius,
                radius * 2.,
                radius * 2.
            };

            // Recessed optical boundary.
            painter.fillEllipse(
                bubble,
                colors.shadow.withAlpha(clarity * .48));

            // Light transmitted around the air pocket.
            painter.fillEllipse(
                {
                    centre.x - radius * .78,
                    centre.y - radius * .78,
                    radius * 1.56,
                    radius * 1.56
                },
                pigment.withAlpha(clarity * .32));

            // Soft illuminated lower rim.
            painter.fillEllipse(
                {
                    centre.x - radius * .58,
                    centre.y + radius * .12,
                    radius * 1.16,
                    radius * .58
                },
                colors.emission.withAlpha(clarity * .48));

            // Small specular highlight.
            painter.fillEllipse(
                {
                    centre.x - radius * .58,
                    centre.y - radius * .65,
                    radius * .65,
                    radius * .42
                },
                colors.rim.withAlpha(clarity * .90));
        }

        // Broad, curved reflection across the gel body.
        painter.fillPath(
            face,
            LinearGradient{
                p(.10, .08),
                p(.72, .65),
                {
                    {0., colors.rim.withAlpha(.40)},
                    {.16, colors.rim.withAlpha(.24)},
                    {.38, colors.rim.withAlpha(.08)},
                    {1., colors.rim.withAlpha(0.)}
                }
            });

        // Soft luminous perimeter, rather than a hard
        // architectural glass edge.
        for (int i = 5; i >= 1; --i) {
            painter.strokePath(
                face,
                colors.emission.withAlpha(
                    (.025 + transmitted * .025) *
                    (6. - i)),
                i * 1.4 * scale);
        }

        painter.strokePath(
            face,
            colors.rim.withAlpha(
                .24 + transmitted * .20),
            1.2 * scale);

        // Curved internal reflection, softened through
        // several progressively wider optical layers.
        Path reflection;
        reflection.moveTo(p(.15, .72));

        reflection.cubicTo(
            p(.23, .54),
            p(.36, .22),
            p(.46, .12));

        for (int i = 5; i >= 1; --i) {
            painter.strokePath(
                reflection,
                colors.rim.withAlpha(.045),
                i * 2.4 * scale);
        }

        painter.strokePath(
            reflection,
            colors.rim.withAlpha(.32),
            1.8 * scale);

        // Diffused internal contour.
        Path ridge;
        ridge.moveTo(p(.14, .86));
        ridge.quadTo(p(.32, .43), p(.47, .18));
        ridge.quadTo(p(.50, .12), p(.55, .23));
        ridge.lineTo(p(.85, .83));

        painter.strokePath(
            ridge,
            colors.emission.withAlpha(
                .06 + diffusion * .16),
            4. * scale);

        painter.strokePath(
            ridge,
            colors.rim.withAlpha(.12),
            1. * scale);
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
