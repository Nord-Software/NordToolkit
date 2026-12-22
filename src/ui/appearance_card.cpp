#include "ui/appearance_card.h"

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
#include "ui/softglass_palette.h"

namespace nord::ui {

AppearanceCard::AppearanceCard(
    SoftGlassPalette palette,
    std::string title,
    std::string description)
    : m_palette(palette)
{
    m_title = addChild<Label>(std::move(title));
    m_title->setFontSize(17.);
    m_title->setWeight(600);
    m_title->setWrap(true);

    m_subtitle = addChild<Label>(std::move(description));
    m_subtitle->setWrap(true);
    m_subtitle->setVisible(!m_subtitle->text().empty());

    setClipsChildren(true);
}

SizeF AppearanceCard::sizeHint() const
{
    return {240., heightForWidth(240.)};
}

double AppearanceCard::heightForWidth(double width) const
{
    const double inner = std::max(1., width - 24.);
    const double preview = inner * .68;

    return 36. + preview
        + m_title->heightForWidth(inner)
        + (m_subtitle->isVisible()
            ? m_subtitle->heightForWidth(inner) + 6.
            : 0.);
}

void AppearanceCard::layout()
{
    constexpr double padding = 12.;

    const double width = std::max(
        1., localRect().width - padding * 2.);

    m_previewBounds = {
        padding, padding, width, width * .68
    };

    double y = m_previewBounds.bottom() + 12.;

    const double titleHeight =
        m_title->heightForWidth(width);

    m_title->setGeometry({
        padding, y, width, titleHeight
    });

    y += titleHeight + 6.;

    m_subtitle->setGeometry({
        padding, y, width,
        m_subtitle->heightForWidth(width)
    });
}

void AppearanceCard::paint(Painter& painter)
{
    const auto& current = Theme::current();

    const auto previewTheme = softGlassTheme(
        current, m_palette, current.darkMode);

    const auto roles = softGlassColors(
        m_palette, current.darkMode);

    const auto activeRoles = softGlassColors(
        current.palette.value_or(SoftGlassPalette::Boreal),
        current.darkMode);

    const bool pressed =
        (m_pointerPressed && m_hovered) || m_keyPressed;

    const auto bounds = localRect();

    paintFrostedSurface(
        painter, bounds, 16.,
        FrostedRole::Structural,
        1., false, current);

    if (m_hovered && isEnabled()) {
        painter.fillRoundedRect(
            bounds, 16.,
            activeRoles.rim.withAlpha(
                pressed ? .04 : .13));
    }

    const auto preview = m_previewBounds;

    if (preview.width < 10.)
        return;

    const double s = preview.width / 240.;

    const auto rect = [&](double x, double y,
                          double w, double h) -> RectF {
        return {
            preview.x + x * s,
            preview.y + y * s,
            w * s, h * s
        };
    };

    painter.save();
    painter.clipRoundedRect(preview, 9. * s);

    // Miniature application window.
    painter.fillRoundedRect(
        preview, 9. * s, roles.matte);

    paintFrostedSurface(
        painter, rect(0., 0., 67., 164.),
        9. * s, FrostedRole::Navigation,
        1., false, previewTheme);

    painter.fillRoundedRect(
        rect(71., 5., 164., 153.),
        7. * s, roles.paper);

    // Window controls.
    for (int i = 0; i < 3; ++i) {
        paintSoftGlassMaterial(
            painter,
            rect(8. + i * 13., 9., 10., 10.),
            3. * s,
            SoftGlassMaterial::Resin,
            previewTheme);
    }

    // Selected and resting navigation destinations.
    for (int i = 0; i < 4; ++i) {
        const double y = 30. + i * 23.;

        paintSoftGlassMaterial(
            painter,
            rect(6., y, 55., 18.),
            4. * s,
            i == 0
                ? SoftGlassMaterial::NavEngaged
                : SoftGlassMaterial::Resin,
            previewTheme);

        const auto ink = i == 0
            ? roles.engraved : roles.navText;

        painter.strokeRoundedRect(
            rect(11., y + 5., 8., 8.),
            2. * s, ink.withAlpha(.85));

        painter.fillRoundedRect(
            rect(24., y + 7., 27., 3.),
            1.5 * s, ink.withAlpha(.72));
    }

    // Application title and secondary text.
    painter.fillRoundedRect(
        rect(83., 16., 86., 7.),
        3. * s, roles.ink);

    painter.fillRoundedRect(
        rect(83., 28., 117., 3.),
        1.5 * s, roles.secondary);

    // Optical resin controls.
    paintSoftGlassMaterial(
        painter, rect(83., 41., 65., 23.),
        6. * s, SoftGlassMaterial::Engaged,
        previewTheme);

    paintSoftGlassMaterial(
        painter, rect(155., 41., 67., 23.),
        6. * s, SoftGlassMaterial::Resin,
        previewTheme);

    painter.fillRoundedRect(
        rect(97., 51., 37., 3.),
        1.5 * s, roles.engraved);

    painter.fillRoundedRect(
        rect(169., 51., 39., 3.),
        1.5 * s, roles.ink);

    // Two miniature content surfaces.
    for (int i = 0; i < 2; ++i) {
        const double x = 83. + i * 72.;

        paintFrostedSurface(
            painter, rect(x, 75., 67., 70.),
            6. * s, FrostedRole::Structural,
            1., false, previewTheme);

        paintSoftGlassMaterial(
            painter, rect(x + 9., 84., 24., 24.),
            6. * s,
            i == 0
                ? SoftGlassMaterial::Engaged
                : SoftGlassMaterial::Resin,
            previewTheme);

        painter.fillRoundedRect(
            rect(x + 15., 90., 12., 12.),
            3. * s, roles.engraved.withAlpha(.65));

        painter.fillRoundedRect(
            rect(x + 9., 119., 42., 4.),
            2. * s, roles.ink);

        painter.fillRoundedRect(
            rect(x + 9., 129., 49., 3.),
            1.5 * s, roles.secondary);
    }

    painter.restore();

    painter.strokeRoundedRect(
        preview, 9. * s, roles.border);

    // Selection is derived from the effective application theme.
    if (isSelected()) {
        painter.strokeRoundedRect(
            bounds.adjusted(1., 1., -1., -1.),
            15., activeRoles.focus, 2);

        const double x = preview.right() - 25.;
        const double y = preview.y + 8.;

        painter.fillEllipse(
            {x, y, 18., 18.}, roles.emission);

        painter.drawLine(
            {x + 4., y + 9.},
            {x + 8., y + 13.},
            roles.engraved, 2.);

        painter.drawLine(
            {x + 8., y + 13.},
            {x + 14., y + 5.},
            roles.engraved, 2.);
    }

    if (hasVisibleFocus()) {
        painter.strokeRoundedRect(
            bounds.adjusted(3., 3., -3., -3.),
            13., activeRoles.focus, 2);
    }
}

void AppearanceCard::pointerEnter()
{
    m_hovered = true;
    requestLayout();
    requestPaint();
}

void AppearanceCard::pointerLeave()
{
    m_hovered = false;
    requestLayout();
    requestPaint();
}

void AppearanceCard::pointerPress(const PointerEvent& event)
{
    if (!isEnabled() || event.button != MouseButton::Left)
        return;

    m_pointerPressed = true;
    requestLayout();
    requestPaint();
}

void AppearanceCard::pointerRelease(const PointerEvent& event)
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

void AppearanceCard::focusIn(FocusReason)
{
    requestLayout();
    requestPaint();
}

void AppearanceCard::focusOut()
{
    m_keyPressed = false;
    requestLayout();
    requestPaint();
}

void AppearanceCard::enabledChanged()
{
    if (!isEnabled()) {
        m_pointerPressed = false;
        m_keyPressed = false;
        m_hovered = false;
    }

    requestLayout();
    requestPaint();
}

bool AppearanceCard::keyPress(const KeyEvent& event)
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

bool AppearanceCard::keyRelease(const KeyEvent& event)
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
