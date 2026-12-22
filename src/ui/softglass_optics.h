#pragma once

#include <algorithm>
#include <cmath>

#include "ui/geometry.h"

namespace nord::ui {

// Artistic optical material model based on Beer-Lambert attenuation.
// Density and thickness are normalized material parameters.
struct SoftGlassOptics
{
    double density = 1.;
    double absorption = 2.4;
    double scattering = .65;

    double transmission(double thickness) const
    {
        const double distance =
            std::clamp(density, 0., 1.) *
            std::max(0., thickness);

        return std::exp(
            -(absorption + scattering) * distance);
    }

    double diffusion(double thickness) const
    {
        return 1. - std::exp(
            -scattering *
            std::clamp(density, 0., 1.) *
            std::max(0., thickness));
    }

    Color pigmentAtThickness(
        Color pigment,
        double thickness) const
    {
        const double distance =
            std::clamp(density, 0., 1.) *
            std::max(0., thickness);

        // Darker pigment channels absorb more light.
        const auto channel = [this, distance](int value) {
            const double normalized = value / 255.;
            const double coefficient =
                absorption * (1. - normalized);

            return static_cast<unsigned char>(
                std::lround(
                    255. * std::exp(
                        -coefficient * distance)));
        };

        Color result = pigment;

        result.r = channel(pigment.r);
        result.g = channel(pigment.g);
        result.b = channel(pigment.b);

        return result.withAlpha(
            1. - transmission(thickness));
    }
};

} // namespace nord::ui
