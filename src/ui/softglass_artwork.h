#pragma once

#include "ui/view.h"

namespace nord::ui {

// A scalable, palette-aware procedural SoftGlass sculpture.
class SoftGlassArtwork : public View
{
public:
    SoftGlassArtwork();

    void setMaterialDensity(double density);
    double materialDensity() const { return m_density; }

    SizeF sizeHint() const override;
    double heightForWidth(double width) const override;

protected:
    void paint(Painter& painter) override;

private:
    unsigned int m_materialSeed;
    double m_density = 1.;
};

} // namespace nord::ui
