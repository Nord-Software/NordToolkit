#pragma once

#include <optional>

#include <functional>
#include <memory>
#include <string>

#include "ui/view.h"
#include "ui/theme.h"

namespace nord::ui {

class Label;
class Icon;

class AppearanceCard : public View
{
public:
    explicit AppearanceCard(
        SoftGlassPalette palette,
        std::string title,
        std::string description = {});

    SoftGlassPalette palette() const { return m_palette; }

    bool isSelected() const
    {
        return Theme::current().palette == m_palette;
    }

    SizeF sizeHint() const override;
    double heightForWidth(double width) const override;

    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }

    std::function<void()> onActivated;

protected:
    void layout() override;
    void paint(Painter& painter) override;

    void pointerEnter() override;
    void pointerLeave() override;
    void pointerPress(const PointerEvent&) override;
    void pointerRelease(const PointerEvent&) override;

    void focusIn(FocusReason) override;
    void focusOut() override;
    void enabledChanged() override;

    bool keyPress(const KeyEvent&) override;
    bool keyRelease(const KeyEvent&) override;

private:
    SoftGlassPalette m_palette;
    RectF m_previewBounds{};
    Label* m_title = nullptr;
    Label* m_subtitle = nullptr;

    bool m_hovered = false;
    bool m_pointerPressed = false;
    bool m_keyPressed = false;
};

} // namespace nord::ui
