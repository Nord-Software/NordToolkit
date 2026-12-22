#include "ui/feature_card.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "ui/color_provider.h"
#include "ui/control_renderer.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/icon.h"
#include "ui/painter.h"
#include "ui/frosted_surface.h"
#include "ui/softglass_material.h"
#include "ui/theme.h"

namespace nord::ui {

FeatureCard::FeatureCard(
    std::string icon,
    std::string title,
    std::string description)
{
    m_preview = addChild<Icon>(std::move(icon), 26.);
    m_preview->setRecessed(true);

    m_arrow = addChild<Icon>("chevron-right", 16.);

    m_title = addChild<Label>(std::move(title));
    m_title->setFontSize(17);
    m_title->setWeight(600);
    m_title->setWrap(true);

    m_subtitle = addChild<Label>(std::move(description));
    m_subtitle->setWrap(true);
    m_subtitle->setVisible(!m_subtitle->text().empty());

    setClipsChildren(true);
}

void FeatureCard::setTitle(std::string title)
{
    m_title->setText(std::move(title));
    requestLayout();
}

void FeatureCard::setSubtitle(std::string subtitle)
{
    m_subtitle->setText(std::move(subtitle));
    m_subtitle->setVisible(!m_subtitle->text().empty());
    requestLayout();
}

void FeatureCard::setSelected(bool selected)
{
    if (m_selected == selected)
        return;

    m_selected = selected;
    requestLayout();
    requestPaint();
}

SizeF FeatureCard::sizeHint() const
{
    return {240., heightForWidth(240.)};
}

double FeatureCard::heightForWidth(double width) const
{
    const double textWidth = std::max(1., width - 36.);

    const double titleHeight = std::max(
        m_title->sizeHint().height,
        m_title->heightForWidth(textWidth));

    const double descriptionHeight = m_subtitle->isVisible()
        ? std::max(
            m_subtitle->sizeHint().height,
            m_subtitle->heightForWidth(textWidth)) + 6.
        : 0.;

    return 96. + titleHeight + descriptionHeight;
}

void FeatureCard::layout()
{
    constexpr double padding = 18.;
    const double width = std::max(
        0., localRect().width - 2. * padding);

    m_previewBounds = {padding, padding, 44., 44.};

    m_preview->setGeometry({
        padding + 9.,
        padding + 9.,
        26., 26.
    });

    m_arrow->setGeometry({
        std::max(padding, localRect().width - padding - 16.),
        padding + 14.,
        16., 16.
    });

    double y = 76.;

    const double titleHeight = std::max(
        m_title->sizeHint().height,
        m_title->heightForWidth(width));

    m_title->setGeometry({
        padding, y, width, titleHeight
    });

    y += titleHeight + 6.;

    if (m_subtitle->isVisible()) {
        const double descriptionHeight = std::max(
            m_subtitle->sizeHint().height,
            m_subtitle->heightForWidth(width));

        m_subtitle->setGeometry({
            padding, y, width, descriptionHeight
        });
    }
}

void FeatureCard::paint(Painter& painter)
{
    const auto& colors = ColorProvider::current();
    const auto& theme = colors.theme();

    paintFrostedSurface(
        painter,
        localRect(),
        16.,
        FrostedRole::Structural,
        1.,
        false,
        theme);

    const ContentTileRenderState state{
        .enabled = isEnabled(),
        .hovered = m_hovered,
        .pressed = (m_pointerPressed && m_hovered)
                   || m_keyPressed,
        .focused = hasVisibleFocus(),
        .selected = m_selected,
        .pigment = m_previewPigment
    };

    controlRenderersFor(theme).paintContentTile(
        painter, m_previewBounds, state, colors);

    if (hasVisibleFocus()) {
        painter.strokeRoundedRect(
            localRect().adjusted(2., 2., -2., -2.),
            14.,
            theme.text);
    }
}

void FeatureCard::pointerEnter()
{
    m_hovered = true;
    requestLayout();
    requestPaint();
}

void FeatureCard::pointerLeave()
{
    m_hovered = false;
    requestLayout();
    requestPaint();
}

void FeatureCard::pointerPress(const PointerEvent& event)
{
    if (!isEnabled() || event.button != MouseButton::Left)
        return;

    m_pointerPressed = true;
    requestLayout();
    requestPaint();
}

void FeatureCard::pointerRelease(const PointerEvent& event)
{
    if (event.button != MouseButton::Left || !m_pointerPressed)
        return;

    m_pointerPressed = false;
    requestLayout();
    requestPaint();

    if (isEnabled() && localRect().contains(event.position)) {
        if (auto activate = onActivated)
            activate();
    }
}

void FeatureCard::focusIn(FocusReason)
{
    requestLayout();
    requestPaint();
}

void FeatureCard::focusOut()
{
    m_keyPressed = false;
    requestLayout();
    requestPaint();
}

void FeatureCard::enabledChanged()
{
    if (!isEnabled()) {
        m_pointerPressed = false;
        m_keyPressed = false;
        m_hovered = false;
    }

    requestLayout();
    requestPaint();
}

bool FeatureCard::keyPress(const KeyEvent& event)
{
    if (!isEnabled() || event.modifiers != NoModifier)
        return false;

    if (event.key == key::Space) {
        m_keyPressed = true;
        requestLayout();
        requestPaint();
        return true;
    }

    if (event.key == key::Return ||
        event.key == key::KeypadEnter) {
        if (auto activate = onActivated)
            activate();

        return true;
    }

    return false;
}

bool FeatureCard::keyRelease(const KeyEvent& event)
{
    if (event.key != key::Space || !m_keyPressed)
        return false;

    m_keyPressed = false;
    requestLayout();
    requestPaint();

    if (isEnabled() && hasFocus()) {
        if (auto activate = onActivated)
            activate();
    }

    return true;
}

} // namespace nord::ui
