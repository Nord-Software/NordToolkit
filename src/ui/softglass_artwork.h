#pragma once

#include "ui/view.h"

namespace nord::ui {

// A scalable, palette-aware procedural SoftGlass sculpture.
class SoftGlassArtwork : public View
{
public:
    SoftGlassArtwork() = default;

    SizeF sizeHint() const override;
    double heightForWidth(double width) const override;

protected:
    void paint(Painter& painter) override;
};

} // namespace nord::ui
