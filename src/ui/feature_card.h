#pragma once

#include <optional>

#include <functional>
#include <memory>
#include <string>

#include "ui/view.h"

namespace nord::ui {

class Label;
class Icon;

class FeatureCard : public View
{
public:
    explicit FeatureCard(
        std::string icon,
        std::string title,
        std::string description = {});

    void setTitle(std::string title);
    void setSubtitle(std::string subtitle);

    void setSelected(bool selected);

    void setPreviewPigment(std::optional<Color> pigment)
    {
        m_previewPigment = pigment;
        requestPaint();
    }
    bool isSelected() const { return m_selected; }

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
    Icon* m_preview = nullptr;
    Icon* m_arrow = nullptr;
    RectF m_previewBounds{};
    std::optional<Color> m_previewPigment;
    Label* m_title = nullptr;
    Label* m_subtitle = nullptr;


    bool m_selected = false;
    bool m_hovered = false;
    bool m_pointerPressed = false;
    bool m_keyPressed = false;
};

} // namespace nord::ui
