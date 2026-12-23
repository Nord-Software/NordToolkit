#include <cstdlib>
#include <string_view>

#if !defined(NORD_TOOLKIT_PORTABLE_ONLY)
#include "base/user_api.h"
#endif

#include "base/process.h"

#if !defined(NORD_TOOLKIT_PORTABLE_ONLY)
#include "base/mime_apps.h"
#endif

#include <initializer_list>
#include "ui/softglass_artwork.h"
#include "ui/breadcrumb_view.h"
#include "ui/window_chrome.h"
#include "ui/frosted_surface.h"
#include "ui/path.h"
#include <cstdlib>
// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/data_grid.h"
#include "ui/tree_view.h"
#include "ui/data_grid_records.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "base/event_loop.h"
#include "ui/animation.h"
#include "ui/application.h"
#include "ui/button.h"
#include "ui/content_tile.h"
#include "ui/feature_card.h"
#include "ui/appearance_card.h"
#include "ui/content_grid.h"
#include <cctype>
#include "ui/menu.h"
#include "ui/check_box.h"
#include "ui/combo_box.h"
#include "ui/dialog_window.h"
#include "ui/icon.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/layout.h"
#include "ui/progress_bar.h"
#include "ui/scroll_view.h"
#include "ui/segmented_control.h"
#include "ui/slider.h"
#include "ui/search_field.h"
#include "ui/rotary_knob.h"
#include "ui/switch.h"
#include "ui/text_area.h"
#include "ui/text_field.h"
#include "ui/theme.h"
#include "ui/color_provider.h"
#include "ui/nord_appearance.h"
#include "ui/softglass_palette.h"
#include "ui/softglass_material.h"
#include "ui/painter.h"
#include "ui/window.h"
#include "ui/window_controls.h"
#include "ui/window_perimeter.h"
#include "ui/header_button.h"
#include "ui/sidebar.h"
#include "ui/split_view.h"
#include "ui/floating_canvas.h"

using namespace nord::ui;

// A fixed frame time, so captures show animations at one phase.
static constexpr uint64_t kCaptureFrameNs = 1000000000;

static Label* heading(Column* column, const std::string& text)
{
    Label* label = column->addChild<Label>(text);
    label->setWeight(600);
    return label;
}

static Row* row(Column* column)
{
    Row* row = column->addChild<Row>();
    row->setSpacing(Theme::current().largeSpacing);
    row->setLayoutHints({.fillWidth = true});
    return row;
}

namespace {

// Every control of the toolkit on one page, for looking at and for pixel
// regression captures.

class MaterialHousing : public View
{
public:
    void setMargins(const Margins& margins)
    {
        m_margins = margins;
        requestLayout();
    }

    void setSpacing(double spacing)
    {
        m_spacing = spacing;
        requestLayout();
    }

    SizeF sizeHint() const override
    {
        const double width =
            6 * 88. + 5 * m_spacing +
            m_margins.horizontal();

        return {width, heightForWidth(width)};
    }

    double heightForWidth(double width) const override
    {
        if (children().empty())
            return m_margins.vertical();

        const auto metrics = measure(width);

        const int rows =
            (int(children().size()) +
             metrics.columns - 1) / metrics.columns;

        return m_margins.vertical() +
            rows * metrics.rowHeight +
            (rows - 1) * m_spacing;
    }

private:
    struct Metrics
    {
        int columns;
        double cellWidth;
        double rowHeight;
    };

    Margins m_margins = Margins::all(16);
    double m_spacing = 16.;

    Metrics measure(double width) const
    {
        const double available = std::max(
            0., width - m_margins.horizontal());

        int columns = 1;

        // Reflow before the samples become too narrow.
        for (int candidate : {6, 3, 2, 1}) {
            if (available >=
                candidate * 72. +
                (candidate - 1) * m_spacing) {
                columns = candidate;
                break;
            }
        }

        const double cellWidth = std::clamp(
            (available -
             (columns - 1) * m_spacing) / columns,
            0., 88.);

        double rowHeight = 0.;

        for (const auto& child : children())
            rowHeight = std::max(
                rowHeight,
                child->heightForWidth(cellWidth));

        return {columns, cellWidth, rowHeight};
    }

protected:
    void layout() override
    {
        const auto metrics = measure(localRect().width);

        const double usedWidth =
            metrics.columns * metrics.cellWidth +
            (metrics.columns - 1) * m_spacing;

        const double left = std::max(
            m_margins.left,
            (localRect().width - usedWidth) / 2);

        int i = 0;

        for (const auto& child : children()) {
            const int column = i % metrics.columns;
            const int row = i / metrics.columns;

            child->setGeometry({
                left + column *
                    (metrics.cellWidth + m_spacing),
                m_margins.top + row *
                    (metrics.rowHeight + m_spacing),
                metrics.cellWidth,
                metrics.rowHeight
            });

            ++i;
        }
    }

    void paint(Painter& painter) override
    {
        const auto& theme = Theme::current();

        const auto roles = softGlassColors(
            theme.palette.value_or(
                SoftGlassPalette::Boreal),
            theme.darkMode);

        const auto rect = localRect();

        paintSoftGlassMaterial(
            painter, rect, 18,
            SoftGlassMaterial::Toolbar, theme);

        if (!theme.reduceTransparency) {
            painter.fillRoundedRect(
                rect, 18,
                LinearGradient::vertical(
                    rect,
                    roles.pigment.withAlpha(.32),
                    roles.pigment.withAlpha(.12)));
        }

        painter.strokeRoundedRect(
            rect, 18, roles.rim.withAlpha(.35));
    }
};

// Demonstration artwork, independent of ContentTile styling.
class ContentPreviewSample : public View
{
public:
    ContentPreviewSample(
        std::string glyph,
        double aspectRatio,
        int variant)
        : m_aspectRatio(aspectRatio),
          m_variant(variant)
    {
        const bool music = glyph == "\u266a";
        const bool video = glyph == "\u25b6";

        m_glyph = addChild<Label>(std::move(glyph));

        if (music || video) {
            m_symbol = addChild<Icon>(
                music
                    ? "nord-category-music"
                    : "nord-category-videos",
                32.);

            m_symbol->setRecessed(true);
            m_glyph->setVisible(false);
        }
        m_glyph->setFontSize(32);
        m_glyph->setWeight(600);
        m_glyph->setRecessed(true);
        m_glyph->setTextAlignment(
            Label::TextAlignment::Center);
        m_glyph->setVerticallyCentered(true);
    }

    SizeF sizeHint() const override
    {
        return {104., 104. / m_aspectRatio};
    }

    Color pigment() const
    {
        static const Color pigments[] = {
            Color::rgb(0x40B5BC),
            Color::rgb(0xC89B58),
            Color::rgb(0x9474CF),
            Color::rgb(0x4CA68C),
            Color::rgb(0x538FCB),
            Color::rgb(0xC36F89)
        };

        return pigments[std::clamp(m_variant, 0, 5)];
    }

protected:
    void layout() override
    {
        m_glyph->setGeometry(localRect());

        if (m_symbol)
            m_symbol->setGeometry(localRect());
    }

private:
    Label* m_glyph = nullptr;
    Icon* m_symbol = nullptr;
    double m_aspectRatio;
    int m_variant;
};

// Editorial illustrations rendered with the actual SoftGlass materials.
class MaterialIllustration : public View
{
public:
    enum class Kind {
        Resin,
        Depth,
        Dewdrop,
        Illumination
    };

    explicit MaterialIllustration(Kind kind)
        : m_kind(kind)
    {
    }

    SizeF sizeHint() const override
    {
        return {600., 180.};
    }

    double heightForWidth(double width) const override
    {
        return std::clamp(width * .32, 110., 220.);
    }

protected:
    void paint(Painter& painter) override
    {
        const auto bounds = localRect();
        const auto& theme = Theme::current();

        const auto colors = softGlassColors(
            theme.palette.value_or(SoftGlassPalette::Boreal),
            theme.darkMode);

        const double scale = std::min(
            bounds.width / 600.,
            bounds.height / 180.);

        if (scale <= 0.)
            return;

        const double ox = (bounds.width - 600. * scale) / 2.;
        const double oy = (bounds.height - 180. * scale) / 2.;

        const auto rect = [&](double x, double y,
                              double w, double h) -> RectF {
            return {
                ox + x * scale,
                oy + y * scale,
                w * scale,
                h * scale
            };
        };

        painter.save();
        painter.clip(bounds);

        switch (m_kind) {
        case Kind::Resin: {
            const Color pigments[] = {
                colors.atmosphere,
                colors.pigment,
                colors.accent,
                colors.emission
            };

            for (int i = 0; i < 4; ++i) {
                paintSoftGlassMaterial(
                    painter,
                    rect(35 + i * 140, 32, 110, 116),
                    24 * scale,
                    SoftGlassMaterial::Resin,
                    theme,
                    SoftGlassProfile::Automatic,
                    pigments[i]);
            }
            break;
        }

        case Kind::Depth: {
            paintSoftGlassMaterial(
                painter, rect(18, 12, 564, 156),
                24 * scale,
                SoftGlassMaterial::Toolbar, theme);

            const SoftGlassMaterial states[] = {
                SoftGlassMaterial::Resin,
                SoftGlassMaterial::Inset,
                SoftGlassMaterial::Engaged
            };

            for (int i = 0; i < 3; ++i) {
                const auto tile = rect(
                    54 + i * 174, 38, 144, 104);

                paintSoftGlassMaterial(
                    painter, tile, 22 * scale,
                    states[i], theme);

                painter.fillEllipse(
                    rect(105 + i * 174, 69, 42, 42),
                    colors.engraved.withAlpha(.75));
            }
            break;
        }

        case Kind::Dewdrop: {
            paintSoftGlassMaterial(
                painter, rect(24, 14, 552, 152),
                24 * scale,
                SoftGlassMaterial::Toolbar, theme);

            paintSoftGlassDewdrop(
                painter, rect(45, 34, 270, 48),
                24 * scale, .25, theme,
                DewdropSurface::Field);

            paintSoftGlassDewdrop(
                painter, rect(45, 98, 270, 48),
                24 * scale, .85, theme,
                DewdropSurface::Field);

            paintSoftGlassDewdrop(
                painter, rect(340, 28, 210, 124),
                20 * scale, .5, theme,
                DewdropSurface::Popup);

            for (int i = 0; i < 3; ++i) {
                painter.fillRoundedRect(
                    rect(360, 47 + i * 34, 155, 7),
                    3 * scale,
                    colors.ink.withAlpha(.55));
            }
            break;
        }

        case Kind::Illumination: {
            for (int i = 0; i < 5; ++i) {
                const double value = i / 4.;
                const double x = 30 + i * 112;

                paintSoftGlassValueHandle(
                    painter,
                    rect(x + 12, 22, 72, 72),
                    36 * scale,
                    value, true, theme);

                paintSoftGlassValueTrack(
                    painter,
                    rect(x, 125, 96, 16),
                    value, value, true, theme);
            }
            break;
        }
        }

        painter.restore();
    }

private:
    Kind m_kind;
};

class MaterialSample : public View
{
public:
    explicit MaterialSample(
        SoftGlassMaterial material, bool focused = false)
        : m_material(material), m_focused(focused)
    {
        m_glyph = addChild<Label>("B");
        m_glyph->setFontSize(36);
        m_glyph->setWeight(600);
        m_glyph->setTextAlignment(
            Label::TextAlignment::Center);
        m_glyph->setVerticallyCentered(true);
        m_glyph->setRecessed(true);
        m_glyph->setFadesWhenDisabled(false);
    }

    SizeF sizeHint() const override
    {
        return {88, 76};
    }

protected:
    void layout() override
    {
        m_glyph->setGeometry(localRect());

        const auto& theme = Theme::current();

        const auto roles = softGlassColors(
            theme.palette.value_or(SoftGlassPalette::Boreal),
            theme.darkMode);

        if (m_material == SoftGlassMaterial::Engaged)
            m_glyph->setColor(roles.engraved);
        else if (m_material == SoftGlassMaterial::Disabled) {
            m_glyph->setColor(theme.disabledText);
            m_glyph->setRecessed(false);
        } else
            m_glyph->setColor(theme.text);
    }

    void paint(Painter& painter) override
    {
        const auto& theme = Theme::current();

        paintSoftGlassMaterial(
            painter, localRect(), 16,
            m_material, theme);

        if (m_focused)
            paintSoftGlassFocus(
                painter, localRect(), 16, theme);
    }

private:
    Label* m_glyph = nullptr;
    SoftGlassMaterial m_material;
    bool m_focused;
};

class PaletteSwatch : public Column
{
public:
    PaletteSwatch(
        SoftGlassPalette palette,
        std::string name,
        Color SoftGlassColors::*role)
    {
        setSpacing(5.);

        auto* sample = addChild<Sample>(palette, role);
        sample->setLayoutHints({.fillWidth = true});

        auto* title = addChild<Label>(std::move(name));
        title->setWeight(600);

        m_value = addChild<Label>();
        m_value->setFontSize(11.);

        m_palette = palette;
        m_role = role;
        updateValue();
    }

    void updateValue()
    {
        const auto colors = softGlassColors(
            m_palette, Theme::current().darkMode);

        const auto color = colors.*m_role;

        constexpr char digits[] = "0123456789ABCDEF";

        std::string hex = "#";

        for (auto channel : {color.r, color.g, color.b}) {
            hex += digits[channel >> 4];
            hex += digits[channel & 15];
        }

        m_value->setText(hex);
        requestPaint();
    }

private:
    class Sample : public View
    {
    public:
        Sample(
            SoftGlassPalette palette,
            Color SoftGlassColors::*role)
            : m_palette(palette), m_role(role)
        {
        }

        SizeF sizeHint() const override
        {
            return {100., 44.};
        }

        double heightForWidth(double) const override
        {
            return 44.;
        }

    protected:
        void paint(Painter& painter) override
        {
            const auto colors = softGlassColors(
                m_palette, Theme::current().darkMode);

            painter.fillRoundedRect(
                localRect(), 8., colors.*m_role);

            painter.strokeRoundedRect(
                localRect(), 8.,
                colors.border.withAlpha(.65));
        }

    private:
        SoftGlassPalette m_palette;
        Color SoftGlassColors::*m_role;
    };

    SoftGlassPalette m_palette;
    Color SoftGlassColors::*m_role = nullptr;
    Label* m_value = nullptr;
};

class PrincipleArtwork : public View
{
public:
    explicit PrincipleArtwork(int principle)
        : m_principle(principle)
    {
    }

    SizeF sizeHint() const override
    {
        return {220., 160.};
    }

    double heightForWidth(double width) const override
    {
        return width * .73;
    }

protected:
    void paint(Painter& painter) override
    {
        const auto bounds = localRect();

        const auto& theme = Theme::current();
        const auto c = softGlassColors(
            theme.palette.value_or(SoftGlassPalette::Boreal),
            theme.darkMode);

        const double s = std::min(
            bounds.width / 220.,
            bounds.height / 160.);

        if (s <= 0.)
            return;

        const double ox = (bounds.width - 220. * s) / 2.;
        const double oy = (bounds.height - 160. * s) / 2.;

        const auto rect = [&](double x, double y,
                              double w, double h) -> RectF {
            return {ox + x*s, oy + y*s, w*s, h*s};
        };

        const auto point = [&](double x, double y) -> PointF {
            return {ox + x*s, oy + y*s};
        };

        const auto glass = [&](double x, double y,
                               double w, double h,
                               double radius, Color pigment) {
            painter.drawShadow(
                rect(x, y+5, w, h),
                radius*s, 8*s, c.shadow.withAlpha(.35));

            painter.fillRoundedRect(
                rect(x, y, w, h), radius*s,
                pigment.withAlpha(.82));

            painter.strokeRoundedRect(
                rect(x, y, w, h), radius*s,
                c.rim.withAlpha(.65), 1.2*s);

            painter.drawLine(
                point(x+radius, y+3),
                point(x+w-radius, y+3),
                c.rim.withAlpha(.45), 1.5*s);
        };

        painter.save();
        painter.clip(bounds);

        switch (m_principle) {
        case 1:
            // A focused application workspace.
            glass(18, 20, 184, 120, 14, c.pigment);
            glass(25, 27, 42, 106, 8, c.navigation);
            glass(74, 27, 121, 106, 8, c.paper);

            for (int i = 0; i < 4; ++i)
                painter.fillRoundedRect(
                    rect(32, 38+i*20, 28, 12),
                    4*s, i == 0 ? c.emission : c.navSelection);

            for (int i = 0; i < 5; ++i)
                painter.fillRoundedRect(
                    rect(86, 43+i*15, i == 4 ? 60 : 94, 4),
                    2*s, c.ink.withAlpha(.55));
            break;

        case 2:
            // Layered optical material samples.
            for (int i = 0; i < 3; ++i) {
                const double y = 25. + i*34.;
                Path face;
                face.moveTo(point(20, y+25));
                face.lineTo(point(110, y));
                face.lineTo(point(200, y+25));
                face.lineTo(point(110, y+52));
                face.close();

                painter.fillPath(
                    face.translated(0., 8*s),
                    c.shadow.withAlpha(.65));

                const Color pigment = i == 0 ? c.atmosphere
                    : i == 1 ? c.pigment : c.emission;

                painter.fillPath(
                    face, LinearGradient{
                        point(20, y), point(200, y+52),
                        {
                            {0., c.rim.withAlpha(.85)},
                            {.4, pigment.withAlpha(.9)},
                            {1., c.navigation.withAlpha(.8)}
                        }
                    });

                painter.strokePath(
                    face, c.rim.withAlpha(.65), 1.5*s);
            }
            break;

        case 3:
            // Illumination communicates an active state.
            for (int i = 0; i < 5; ++i) {
                const double r = 54. - i*7.;
                painter.fillEllipse(
                    rect(150-r, 80-r, 2*r, 2*r),
                    c.emission.withAlpha(.07));
            }

            glass(24, 48, 172, 64, 32, c.navigation);

            painter.fillEllipse(
                rect(133, 55, 50, 50),
                c.emission);

            painter.fillEllipse(
                rect(143, 62, 19, 10),
                c.rim.withAlpha(.65));

            painter.strokeRoundedRect(
                rect(24, 48, 172, 64),
                32*s, c.emission.withAlpha(.65), 2*s);
            break;

        case 4:
            // Clear targets, contrast and visible focus.
            glass(22, 18, 176, 124, 14, c.paper);

            painter.fillRoundedRect(
                rect(39, 35, 110, 9), 4*s, c.ink);

            for (int i = 0; i < 3; ++i)
                painter.fillRoundedRect(
                    rect(39, 54+i*13, 140-i*15, 5),
                    2*s, c.secondary);

            glass(39, 102, 68, 25, 8, c.accent);

            painter.strokeRoundedRect(
                rect(35, 98, 76, 33),
                10*s, c.focus, 2*s);

            painter.fillRoundedRect(
                rect(52, 112, 42, 5),
                2*s, c.selectedText);
            break;

        case 5:
            // A generously cushioned lounge chair.
            glass(61, 116, 14, 31, 5, c.navigation);
            glass(146, 116, 14, 31, 5, c.navigation);

            glass(48, 13, 124, 94, 30, c.pigment);
            glass(58, 23, 104, 76, 26, c.atmosphere);

            glass(39, 88, 142, 40, 18, c.pigment);
            glass(49, 85, 122, 27, 13, c.surface);

            glass(24, 65, 36, 59, 17, c.accent);
            glass(160, 65, 36, 59, 17, c.accent);

            painter.drawLine(
                point(79, 49), point(141, 49),
                c.rim.withAlpha(.4), 1.5*s);
            break;
        }

        painter.restore();
    }

private:
    int m_principle;
};

class OpticalIconTile : public View
{
public:
    explicit OpticalIconTile(const std::string& name)
    {
        m_icon = addChild<Icon>(name, 40);
        m_icon->setRecessed(true);
    }

    void setIllumination(double value)
    {
        m_illumination = std::clamp(value, 0., 1.);
        m_icon->setIllumination(m_illumination);
        requestPaint();
    }

    SizeF sizeHint() const override
    {
        return {72., 72.};
    }

    void layout() override
    {
        const auto r = localRect();

        m_icon->setGeometry({
            (r.width - 40.) / 2.,
            (r.height - 40.) / 2.,
            40., 40.
        });
    }

    void paint(Painter& painter) override
    {
        paintSoftGlassMaterial(
            painter, localRect(), 16.,
            SoftGlassMaterial::Resin,
            Theme::current());

        paintSoftGlassIllumination(
            painter, localRect(), 16.,
            m_illumination, Theme::current());
    }

private:
    Icon* m_icon = nullptr;
    double m_illumination = 0.;
};


class MotionSample : public View
{
public:
    enum class Kind {
        Continuity,
        Illumination,
        Compression,
        Easing
    };

    MotionSample(Window* window, Kind kind)
        : m_kind(kind)
        , m_animation(window)
    {
        m_animation.setDuration(
            std::chrono::milliseconds(650));

        m_animation.setEasing(
            kind == Kind::Easing
                ? Animation::Easing::Linear
                : Animation::Easing::InOutCubic);

        m_animation.onUpdate = [this](double value) {
            m_progress = m_start +
                (m_target - m_start) * value;
            requestPaint();
        };
    }

    SizeF sizeHint() const override
    {
        return {600, 180};
    }

    double heightForWidth(double) const override
    {
        return m_kind == Kind::Easing ? 220. : 180.;
    }

    void setReducedMotion(bool reduced)
    {
        m_reduced = reduced;

        if (reduced) {
            m_animation.stop();
            m_progress = m_target;
            requestPaint();
        }
    }

    void activate()
    {
        m_animation.stop();

        if (m_kind == Kind::Easing) {
            m_progress = 0.;
            m_target = 1.;
        } else {
            m_target = m_target > 0.5 ? 0. : 1.;
        }

        m_start = m_progress;

        if (m_reduced || Theme::current().reduceMotion) {
            m_progress = m_target;
            requestPaint();
            return;
        }

        m_animation.start();
    }

protected:
    void paint(Painter& painter) override
    {
        const auto& theme = Theme::current();
        const auto colors = softGlassColors(
            theme.palette.value_or(SoftGlassPalette::Boreal),
            theme.darkMode);

        const auto bounds = localRect();
        const double w = bounds.width;
        const double h = bounds.height;
        const double t = m_progress;

        if (w < 48. || h < 48.)
            return;

        paintSoftGlassMaterial(
            painter, bounds, 16.,
            SoftGlassMaterial::Toolbar, theme);

        if (m_kind == Kind::Continuity) {
            const double width =
                64. + (std::min(w - 32., 420.) - 64.) * t;

            const double height = 64. + 72. * t;

            const RectF body{
                (w - width) / 2.,
                (h - height) / 2.,
                width, height};

            paintSoftGlassMaterial(
                painter, body, 16.,
                SoftGlassMaterial::Resin, theme);

            painter.fillRoundedRect(
                {body.x + 16., body.y + 16., 32., 32.},
                8., colors.well);

            painter.fillRoundedRect(
                {body.x + 24., body.y + 24., 16., 16.},
                4., colors.accent);

            if (t > 0.15 && width > 100.) {
                const double lineWidth = width - 80.;

                painter.fillRoundedRect(
                    {body.x + 64., body.y + 22.,
                     lineWidth, 7.},
                    3., colors.ink.withAlpha(t * 0.7));

                painter.fillRoundedRect(
                    {body.x + 64., body.y + 36.,
                     lineWidth * 0.65, 5.},
                    2., colors.secondary.withAlpha(t));
            }

            if (t > 0.5) {
                painter.fillRoundedRect(
                    {body.x + 16., body.y + 64.,
                     width - 32., height - 80.},
                    8., colors.well.withAlpha(t));
            }
        }

        if (m_kind == Kind::Compression) {
            const double width = std::min(144., w - 32.);
            const RectF housing{
                (w - width) / 2.,
                (h - 112.) / 2.,
                width, 112.};

            paintSoftGlassMaterial(
                painter, housing, 24.,
                SoftGlassMaterial::Inset, theme);

            const RectF body{
                housing.x + 8. + 4. * t,
                housing.y + 8. + 6. * t,
                housing.width - 16. - 8. * t,
                housing.height - 16. - 8. * t};

            paintSoftGlassMaterial(
                painter, body, 18.,
                t > 0.85
                    ? SoftGlassMaterial::Pressed
                    : SoftGlassMaterial::Resin,
                theme);

            paintSoftGlassIllumination(
                painter, body, 18., t, theme);

            painter.fillRoundedRect(
                {w / 2. - 18., h / 2. - 4. + 3. * t,
                 36., 8.},
                4., t > 0.
                    ? softGlassValueLight(t, theme)
                    : colors.engraved);
        }

        if (m_kind == Kind::Illumination) {
            const RectF body{
                (w - 112.) / 2.,
                (h - 112.) / 2.,
                112., 112.};

            paintSoftGlassMaterial(
                painter, body, 26.,
                SoftGlassMaterial::Resin, theme);

            paintSoftGlassIllumination(
                painter, body, 26., t, theme);

            const Color light = t > 0.
                ? softGlassValueLight(t, theme)
                : colors.engraved;

            painter.fillEllipse(
                {w / 2. - 16., h / 2. - 16.,
                 32., 32.}, light);
        }

        if (m_kind == Kind::Easing) {
            const double values[] = {
                t,
                1. - (1. - t) * (1. - t),
                t < 0.5
                    ? 4. * t * t * t
                    : 1. - 4. * (1. - t) *
                        (1. - t) * (1. - t),
                t * t
            };

            for (int i = 0; i < 4; ++i) {
                const double y = 20. + i * 48.;

                paintSoftGlassMaterial(
                    painter, {18., y, w - 36., 36.},
                    12., SoftGlassMaterial::Inset, theme);

                const double x =
                    22. + (w - 72.) * values[i];

                paintSoftGlassMaterial(
                    painter, {x, y + 4., 28., 28.},
                    9., SoftGlassMaterial::Resin, theme);

                paintSoftGlassIllumination(
                    painter, {x, y + 4., 28., 28.},
                    9., 0.75, theme);
            }
        }
    }

private:
    Kind m_kind;
    Animation m_animation;
    double m_progress = 0.;
    double m_start = 0.;
    double m_target = 0.;
    bool m_reduced = false;
};

class Gallery
{
public:
    explicit Gallery(Window& window, bool captureMode = false);

    std::unique_ptr<View> takeRoot() { return std::move(m_root); }
    // The header and the whole page, unscrolled.
    double contentHeight(double width) const;

private:
    Window& m_window;
    ButtonGroup m_group;
    Animation m_motion;
    bool m_galleryReducedMotion = false;

#if !defined(NORD_TOOLKIT_PORTABLE_ONLY)
    std::unique_ptr<nord::base::UserApiClient> m_sessionApi;
#endif
    std::unique_ptr<ConfirmDialog> m_confirm;
    std::unique_ptr<DialogWindow> m_details;
    std::unique_ptr<View> m_root;
    Sidebar* m_header = nullptr;
    SplitView* m_split = nullptr;
    Column* m_page = nullptr;
};

} // namespace

Gallery::Gallery(Window& window, bool captureMode)
    : m_window(window)
    , m_motion(&window)
{
    auto root = std::make_unique<WindowChrome>();

    m_split = root.get();

    m_window.setTopDragHeight(42);

    m_header = root->sidebar();

    m_header->setLayoutHints({
        .fillWidth = true,
        .fillHeight = true
    });

    m_header->setMargins({12, 50, 12, 12});

    auto* controls = root->topLeadingControls();

    controls->addChild<WindowControls>();

    auto* collapse =
        controls->addChild<HeaderButton>("", 26);

    collapse->setGlyph("chevron-left", 16);
    collapse->setMovesWindow(false);
    collapse->setToolTip("Hide sidebar");

    enum Destination {
        Overview,
        DesignPhilosophy,
        SoftGlass,
        Iconography,
        Motion,
        Appearance,
        Controls,
        Inputs,
        Navigation,
        Surfaces,
        DataPresentation,
        ContentDiscovery,
        Feedback,
        Credits,
        DestinationCount
    };

    m_header->addDestination("Overview", "info");
    m_header->addDestination("Design Philosophy", "info");

    auto* foundations = m_header->addGroup("Foundations");
    foundations->addDestination("SoftGlass", "folder");
    foundations->addDestination("Iconography", "folder");
    foundations->addDestination("Motion", "folder");
    foundations->addDestination("Appearance", "folder");

    auto* components = m_header->addGroup("Components");
    components->addDestination("Controls", "folder");
    components->addDestination("Inputs", "folder");
    components->addDestination("Navigation", "folder");
    components->addDestination("Surfaces", "folder");
    components->addDestination("Data Presentation", "folder");
    components->addDestination("Content Discovery", "grid");
    components->addDestination("Feedback", "folder");

    m_header->addDestination("Credits", "info");

    std::vector<ScrollView*> scrollPages;
    std::vector<Column*> contentPages;

    const auto makePage = [&](View** destination = nullptr) -> Column* {
        auto* scroll =
            root->contentPane()->addChild<ScrollView>();

        scroll->setLayoutHints({
            .fillWidth = true,
            .fillHeight = true
        });

        auto* content = scroll->setContent<Column>();
        content->setMargins(Margins::all(24));
        content->setSpacing(14);

        if (destination)
            *destination = scroll;

        scrollPages.push_back(scroll);
        contentPages.push_back(content);

        return content;
    };

    std::vector<View*> routes(DestinationCount, nullptr);

    auto* discoveryPage = makePage(&routes[ContentDiscovery]);
    m_page = discoveryPage;

    const auto categoryPage = [&](Destination destination) -> Column* {
        return captureMode ? discoveryPage : makePage(&routes[destination]);
    };

    Column* materialPage = discoveryPage;

    if (!captureMode) {
        auto* materialScroll =
            root->contentPane()->addChild<ScrollView>();

        materialScroll->setLayoutHints({
            .fillWidth = true,
            .fillHeight = true
        });

        materialScroll->setRevealFocusedChild(true);

        auto* materialLayout =
            materialScroll->setContent<ConstrainedColumn>(960.);

        materialPage = materialLayout->content();
        materialPage->setMargins(Margins::all(24));
        materialPage->setSpacing(20.);

        scrollPages.push_back(materialScroll);
        contentPages.push_back(materialPage);
        routes[SoftGlass] = materialScroll;
    }
    Column* controlsPage = discoveryPage;

    if (!captureMode) {
        auto* controlsScroll =
            root->contentPane()->addChild<ScrollView>();

        controlsScroll->setLayoutHints({
            .fillWidth = true,
            .fillHeight = true
        });

        controlsScroll->setRevealFocusedChild(true);

        auto* controlsLayout =
            controlsScroll->setContent<ConstrainedColumn>(960.);

        controlsPage = controlsLayout->content();
        controlsPage->setMargins(Margins::all(24));
        controlsPage->setSpacing(20.);

        scrollPages.push_back(controlsScroll);
        contentPages.push_back(controlsPage);
        routes[Controls] = controlsScroll;
    }
    Column* navigationPage = discoveryPage;

    if (!captureMode) {
        auto* navigationScroll =
            root->contentPane()->addChild<ScrollView>();

        navigationScroll->setLayoutHints({
            .fillWidth = true,
            .fillHeight = true
        });

        navigationScroll->setRevealFocusedChild(true);

        auto* navigationLayout =
            navigationScroll->setContent<ConstrainedColumn>(960.);

        navigationPage = navigationLayout->content();
        navigationPage->setMargins(Margins::all(24));
        navigationPage->setSpacing(20.);

        scrollPages.push_back(navigationScroll);
        contentPages.push_back(navigationPage);
        routes[Navigation] = navigationScroll;
    }
    Column* surfacesPage = discoveryPage;

    if (!captureMode) {
        auto* surfacesScroll =
            root->contentPane()->addChild<ScrollView>();

        surfacesScroll->setLayoutHints({
            .fillWidth = true,
            .fillHeight = true
        });

        surfacesScroll->setRevealFocusedChild(true);

        auto* surfacesLayout =
            surfacesScroll->setContent<ConstrainedColumn>(960.);

        surfacesPage = surfacesLayout->content();
        surfacesPage->setMargins(Margins::all(24));
        surfacesPage->setSpacing(20.);

        scrollPages.push_back(surfacesScroll);
        contentPages.push_back(surfacesPage);
        routes[Surfaces] = surfacesScroll;
    }
    auto* dataPage = categoryPage(DataPresentation);
    Column* inputsPage = discoveryPage;

    if (!captureMode) {
        auto* inputsScroll =
            root->contentPane()->addChild<ScrollView>();

        inputsScroll->setLayoutHints({
            .fillWidth = true,
            .fillHeight = true
        });

        inputsScroll->setRevealFocusedChild(true);

        auto* inputsLayout =
            inputsScroll->setContent<ConstrainedColumn>(960.);

        inputsPage = inputsLayout->content();
        inputsPage->setMargins(Margins::all(24));
        inputsPage->setSpacing(20.);

        scrollPages.push_back(inputsScroll);
        contentPages.push_back(inputsPage);
        routes[Inputs] = inputsScroll;
    }
    Column* feedbackPage = discoveryPage;

    if (!captureMode) {
        auto* feedbackScroll =
            root->contentPane()->addChild<ScrollView>();

        feedbackScroll->setLayoutHints({
            .fillWidth = true,
            .fillHeight = true
        });

        feedbackScroll->setRevealFocusedChild(true);

        auto* feedbackLayout =
            feedbackScroll->setContent<ConstrainedColumn>(960.);

        feedbackPage = feedbackLayout->content();
        feedbackPage->setMargins(Margins::all(24));
        feedbackPage->setSpacing(20.);

        scrollPages.push_back(feedbackScroll);
        contentPages.push_back(feedbackPage);

        routes[Feedback] = feedbackScroll;
    }
    Column* motionPage = discoveryPage;

    if (!captureMode) {
        auto* motionScroll =
            root->contentPane()->addChild<ScrollView>();

        motionScroll->setLayoutHints({
            .fillWidth = true, .fillHeight = true});
        motionScroll->setRevealFocusedChild(true);

        auto* motionLayout =
            motionScroll->setContent<ConstrainedColumn>(960.);

        motionPage = motionLayout->content();
        motionPage->setMargins(Margins::all(24));
        motionPage->setSpacing(20.);

        scrollPages.push_back(motionScroll);
        contentPages.push_back(motionPage);
        routes[Motion] = motionScroll;
    }
    Column* iconsPage = discoveryPage;

    if (!captureMode) {
        auto* iconScroll =
            root->contentPane()->addChild<ScrollView>();

        iconScroll->setLayoutHints({
            .fillWidth = true, .fillHeight = true
        });

        iconScroll->setRevealFocusedChild(true);

        auto* iconLayout =
            iconScroll->setContent<ConstrainedColumn>(960.);

        iconsPage = iconLayout->content();
        iconsPage->setMargins(Margins::all(24));
        iconsPage->setSpacing(20.);

        scrollPages.push_back(iconScroll);
        contentPages.push_back(iconsPage);
        routes[Iconography] = iconScroll;
    }

    Column* page = discoveryPage;

    if (captureMode)
        heading(page, "Content Discovery");

    {
        auto* dashboard = page->addChild<Column>();

        dashboard->setSpacing(
            captureMode ? Theme::current().mediumSpacing : 20.);

        dashboard->setLayoutHints({
            .fillWidth = true
        });

        Column* discovery = dashboard;

        if (!captureMode) {
            auto* welcome = dashboard->addChild<FrostedSurface>(
                FrostedRole::Navigation);

            welcome->setLayoutHints({.fillWidth = true});
            welcome->setMargins(Margins::all(26));
            welcome->setSpacing(10.);
            welcome->setCornerRadius(20.);
            welcome->setDensity(.82);

            const ColorRecipe foreground{
                [](const ColorProvider& provider) {
                    return softGlassColors(
                        Theme::current().palette.value_or(
                            SoftGlassPalette::Boreal),
                        provider.darkMode()).navText;
                }
            };

            const auto addLabel = [&](
                const char* text, double size, int weight)
            {
                auto* label = welcome->addChild<Label>(text);
                label->setFontSize(size);
                label->setWeight(weight);
                label->setColor(foreground);
                label->setWrap(true);
                label->setLayoutHints({.fillWidth = true});
                return label;
            };

            addLabel("NORD TOOLKIT / COMPONENTS", 11., 600)
                ->setLetterSpacing(2.);

            addLabel("Content within reach.", 36., 600);
            addLabel(
                "Recognizable previews. Natural discovery.",
                20., 600);
            addLabel(
                "Explore content tiles, responsive grids, "
                "category selection and searchable collections.",
                14., 400);

            auto* surface = dashboard->addChild<FrostedSurface>(
                FrostedRole::Structural);

            surface->setLayoutHints({.fillWidth = true});
            surface->setMargins(Margins::all(18));
            surface->setSpacing(12.);
            surface->setCornerRadius(16.);

            discovery = surface;
        }

        auto* search = discovery->addChild<SearchField>(
            "Search content");

        search->setLayoutHints({.fillWidth = true});

        auto* categories =
            discovery->addChild<SegmentedControl>(
                std::vector<std::string>{
                    "All",
                    "Applications",
                    "Documents",
                    "Music",
                    "Videos"
                },
                SegmentedControl::Style::Options);

        categories->setItemIcons({
            "grid",
            "nord-category-apps",
            "file",
            "nord-category-music",
            "nord-category-videos"
        });

        categories->setLayoutHints({
            .fillWidth = true
        });

        Label* resultStatus = nullptr;
        Label* activityStatus = nullptr;

        if (!captureMode) {
            resultStatus = discovery->addChild<Label>(
                "Showing all items");

            resultStatus->setFontSize(12.);
            resultStatus->setWrap(true);

            auto* activity = dashboard->addChild<FrostedSurface>(
                FrostedRole::Structural);

            activity->setLayoutHints({.fillWidth = true});
            activity->setMargins(Margins::all(16));
            activity->setCornerRadius(14.);
            activity->setSpacing(6.);

            auto* title = activity->addChild<Label>(
                "Content tile activation");

            title->setWeight(600);

            activityStatus = activity->addChild<Label>(
                "Activate a tile to observe its action callback.");

            activityStatus->setWrap(true);
            activityStatus->setLayoutHints({.fillWidth = true});
        }

        const auto sectionSurface = [&](Column* parent) -> Column* {
            if (captureMode)
                return parent;

            auto* surface = parent->addChild<FrostedSurface>(
                FrostedRole::Structural);

            surface->setLayoutHints({.fillWidth = true});
            surface->setMargins(Margins::all(18));
            surface->setSpacing(12.);
            surface->setCornerRadius(16.);

            return surface;
        };

        auto* appSurface = sectionSurface(dashboard);
        auto* documentSurface = sectionSurface(dashboard);

        // Full-width application and document sections.

        auto* apps = appSurface->addChild<ContentSection>(
            "Applications", 6, 86., 132., true);

        auto* documents =
            documentSurface->addChild<ContentSection>(
                "Documents", 4, 120., 280., true);

        apps->setLayoutHints({.fillWidth = true});
        documents->setLayoutHints({.fillWidth = true});

        // Responsive, adjacent media sections.

        auto* media = dashboard->addChild<ContentGrid>(
            2, 260.);

        media->setLayoutHints({.fillWidth = true});

        auto* music = media->addChild<ContentSection>(
            "Music", 3, 76., 190.);

        auto* videos = media->addChild<ContentSection>(
            "Videos", 2, 110., 280.);

        struct Entry {
            ContentTile* tile;
            std::string name;
            int category;
        };

        auto entries =
            std::make_shared<std::vector<Entry>>();

        const auto addTile = [&](
            ContentSection* section,
            std::unique_ptr<View> preview,
            std::string name,
            double ratio,
            int category)
        {
            std::optional<Color> pigment;

            if (auto* sample =
                    dynamic_cast<ContentPreviewSample*>(
                        preview.get())) {
                pigment = sample->pigment();
            }

            auto* tile =
                section->grid()->addChild<ContentTile>(
                    std::move(preview),
                    name,
                    "",
                    ratio);

            tile->setPreviewPigment(pigment);

            entries->push_back({
                tile, name, category
            });

            tile->onActivated = [activityStatus, name, category] {
                if (!activityStatus)
                    return;

                activityStatus->setText(
                    std::string(category == 1
                        ? "Application tile activated: "
                        : "Content tile activated: ") + name);
            };

            return tile;
        };

        // Use available icon-theme artwork without recoloring
        // or imposing additional icon containers.

        const auto addApp = [&](
            const char* name,
            const char* icon,
            const char* fallback,
            int variant)
        {
            auto artwork =
                std::make_unique<ThemeIcon>(icon, 56.);

            std::unique_ptr<View> preview;

            if (!artwork->path().empty()) {
                preview = std::move(artwork);
            } else {
                preview =
                    std::make_unique<ContentPreviewSample>(
                        fallback, 1., variant);
            }

            addTile(
                apps,
                std::move(preview),
                name, 1., 1);
        };

        addApp("Browser", "web-browser", "B", 0);
        addApp("Write", "accessories-text-editor", "W", 1);
        addApp("Files", "system-file-manager", "F", 4);
        addApp("Settings", "preferences-system", "S", 5);
        addApp("App Center", "system-software-install", "A", 2);
        addApp("Terminal", "utilities-terminal", "T", 3);

        // Landscape document previews, as in the concept.

        for (const char* name : {
            "Project notes",
            "Manuscript",
            "Design report",
            "Development"
        }) {
            addTile(
                documents,
                std::make_unique<ContentPreviewSample>(
                    "DOC", 2.4, 1),
                name, 2.4, 2);
        }

        // Music: three compact artwork previews.

        addTile(
            music,
            std::make_unique<ContentPreviewSample>(
                "\u266a", 1.2, 0),
            "Boreal", 1.9, 3);

        addTile(
            music,
            std::make_unique<ContentPreviewSample>(
                "\u266a", 1.2, 2),
            "Aurora", 1.9, 3);

        addTile(
            music,
            std::make_unique<ContentPreviewSample>(
                "\u266a", 1.2, 3),
            "Tundra", 1.9, 3);

        // Videos: two wide thumbnails.

        addTile(
            videos,
            std::make_unique<ContentPreviewSample>(
                "\u25b6", 2., 3),
            "Mountain film", 2.6, 4);

        addTile(
            videos,
            std::make_unique<ContentPreviewSample>(
                "\u25b6", 2., 0),
            "Northern coast", 2.6, 4);

        // Shared category and search filtering.

        const auto refresh = [
            categories, search, entries,
            apps, documents, music, videos, media,
            dashboard, appSurface, documentSurface, resultStatus
        ] {
            const int selected =
                categories->currentIndex();

            const auto lowercase = [](std::string text) {
                for (auto& c : text) {
                    c = static_cast<char>(
                        std::tolower(
                            static_cast<unsigned char>(c)));
                }
                return text;
            };

            const auto query = lowercase(search->text());

            bool visible[5] = {};
            int matches = 0;

            for (const auto& entry : *entries) {
                const bool matchesCategory =
                    selected == 0 ||
                    selected == entry.category;

                const bool matchesSearch =
                    query.empty() ||
                    lowercase(entry.name).find(query)
                        != std::string::npos;

                const bool show =
                    matchesCategory && matchesSearch;

                entry.tile->setVisible(show);

                if (show) {
                    visible[entry.category] = true;
                    ++matches;
                }
            }

            if (resultStatus) {
                resultStatus->setText(
                    matches == 0
                        ? "No matching items. Try another search."
                        : std::to_string(matches) +
                            (matches == 1
                                ? " matching item"
                                : " matching items"));
            }

            if (appSurface != dashboard)
                appSurface->setVisible(visible[1]);

            if (documentSurface != dashboard)
                documentSurface->setVisible(visible[2]);

            apps->setVisible(visible[1]);
            documents->setVisible(visible[2]);
            music->setVisible(visible[3]);
            videos->setVisible(visible[4]);

            media->setVisible(
                visible[3] || visible[4]);
        };

        categories->onCurrentChanged =
            [refresh](int) { refresh(); };

        search->onTextChanged = refresh;

        apps->onViewAll = [categories, refresh] {
            categories->setCurrentIndex(1);
            refresh();
        };

        documents->onViewAll = [categories, refresh] {
            categories->setCurrentIndex(2);
            refresh();
        };

        refresh();
    }



    page = materialPage;

    if (!captureMode) {
        const auto editorial = [](
            Column* parent,
            const char* text,
            double size,
            int weight)
        {
            auto* label = parent->addChild<Label>(text);
            label->setFontSize(size);
            label->setWeight(weight);
            label->setWrap(true);
            label->setLayoutHints({.fillWidth = true});
            return label;
        };

        auto* hero = page->addChild<FrostedSurface>(
            FrostedRole::Navigation);

        hero->setLayoutHints({.fillWidth = true});
        hero->setMargins(Margins::all(26));
        hero->setSpacing(14.);
        hero->setCornerRadius(20.);
        hero->setDensity(.82);

        const ColorRecipe foreground{
            [](const ColorProvider& provider) {
                const auto& theme = Theme::current();
                return softGlassColors(
                    theme.palette.value_or(
                        SoftGlassPalette::Boreal),
                    provider.darkMode()).navText;
            }
        };

        auto* eyebrow = editorial(
            hero, "THE SOFTGLASS DESIGN LANGUAGE", 11., 600);

        eyebrow->setLetterSpacing(2.);
        eyebrow->setColor(foreground);

        editorial(
            hero, "Software with substance.",
            36., 600)->setColor(foreground);

        editorial(
            hero,
            "Light, material and depth in service of human comfort.",
            20., 600)->setColor(foreground);

        editorial(
            hero,
            "SoftGlass gives digital interfaces a physical "
            "character through optical resin, pigmentation, "
            "engraving and responsive illumination. These "
            "qualities help people understand and comfortably "
            "interact with their computing environment.",
            14., 400)->setColor(foreground);

        auto* artwork = hero->addChild<SoftGlassArtwork>();
        artwork->setLayoutHints({.fillWidth = true});

        editorial(page, "The material language", 26., 600);

        const auto section = [&](
            const char* number,
            const char* title,
            const char* statement,
            const char* description,
            MaterialIllustration::Kind kind)
        {
            auto* panel = page->addChild<FrostedSurface>(
                FrostedRole::Structural);

            panel->setLayoutHints({.fillWidth = true});
            panel->setMargins(Margins::all(22));
            panel->setSpacing(12.);
            panel->setCornerRadius(16.);

            editorial(panel, number, 11., 600)
                ->setLetterSpacing(2.);

            editorial(panel, title, 24., 600);
            editorial(panel, statement, 17., 600);

            auto* illustration =
                panel->addChild<MaterialIllustration>(kind);

            illustration->setLayoutHints({.fillWidth = true});

            editorial(panel, description, 14., 400);
        };

        section(
            "MATERIAL 01",
            "Optical resin",
            "Color lives within the material.",
            "Pigmentation, polished edges and optical depth "
            "give surfaces their individual character while "
            "maintaining a coherent material identity.",
            MaterialIllustration::Kind::Resin);

        section(
            "MATERIAL 02",
            "Physical depth",
            "Geometry communicates purpose.",
            "Raised controls invite interaction. Recessed "
            "surfaces provide a sense of containment. Engaged "
            "materials communicate an active relationship "
            "between the user and the interface.",
            MaterialIllustration::Kind::Depth);

        section(
            "MATERIAL 03",
            "Dewdrop",
            "Optical clarity within the interface.",
            "Dewdrop surfaces distinguish fields and floating "
            "interfaces through their optical character, "
            "helping separate interactive content from its "
            "surroundings.",
            MaterialIllustration::Kind::Dewdrop);

        section(
            "MATERIAL 04",
            "Illumination",
            "Light carries information.",
            "Graduated illumination communicates changing "
            "values, focus and interaction states. Light "
            "should complement other visual cues and remain "
            "comfortable across different appearances.",
            MaterialIllustration::Kind::Illumination);

        editorial(
            page, "Explore the material states", 26., 600);

        editorial(
            page,
            "Compare how the same optical body responds "
            "to different interaction states.",
            14., 400);
    }

    if (Theme::current().palette) {
        Column* laboratory = page;

        if (!captureMode) {
            auto* panel = page->addChild<FrostedSurface>(
                FrostedRole::Structural);

            panel->setLayoutHints({.fillWidth = true});
            panel->setMargins(Margins::all(22));
            panel->setSpacing(12.);
            panel->setCornerRadius(16.);

            laboratory = panel;

            auto* eyebrow = panel->addChild<Label>(
                "MATERIAL LABORATORY");

            eyebrow->setFontSize(11.);
            eyebrow->setWeight(600);
            eyebrow->setLetterSpacing(2.);

            auto* title = panel->addChild<Label>(
                "The optical body");

            title->setFontSize(24.);
            title->setWeight(600);
            title->setWrap(true);
            title->setLayoutHints({.fillWidth = true});

            auto* statement = panel->addChild<Label>(
                "One material. Six expressions.");

            statement->setFontSize(17.);
            statement->setWeight(600);
            statement->setWrap(true);
            statement->setLayoutHints({.fillWidth = true});
        } else {
            heading(page, "SoftGlass Material Laboratory");
        }

        auto* materials =
            laboratory->addChild<MaterialHousing>();

        materials->setLayoutHints({.fillWidth = true});
        materials->setMargins(Margins::all(24));
        materials->setSpacing(20);

        const auto sample = [&](const char* name,
                                SoftGlassMaterial material,
                                bool focused = false) {
            Column* column = materials->addChild<Column>();
            column->setSpacing(6);
            auto* tile =
                column->addChild<MaterialSample>(
                    material, focused);

            tile->setLayoutHints({.fillWidth = true});

            auto* label = column->addChild<Label>(name);
            label->setLayoutHints({.fillWidth = true});
            label->setTextAlignment(
                Label::TextAlignment::Center);
        };

        sample("Resting", SoftGlassMaterial::Resin);
        sample("Hover", SoftGlassMaterial::Hovered);
        sample("Pressed", SoftGlassMaterial::Pressed);
        sample("Engaged", SoftGlassMaterial::Engaged);
        sample("Disabled", SoftGlassMaterial::Disabled);
        sample("Focus", SoftGlassMaterial::Resin, true);

        if (!captureMode) {
            auto* description = laboratory->addChild<Label>(
                "Each state preserves the identity of the "
                "underlying material while communicating "
                "availability, interaction, selection and "
                "keyboard focus through depth and illumination.");

            description->setFontSize(14.);
            description->setWrap(true);
            description->setLayoutHints({.fillWidth = true});
        }
    }

    page = controlsPage;

    auto* controlsRoot = controlsPage;

    if (!captureMode) {
        auto* hero = controlsRoot->addChild<FrostedSurface>(
            FrostedRole::Navigation);

        hero->setLayoutHints({.fillWidth = true});
        hero->setMargins(Margins::all(26));
        hero->setSpacing(14.);
        hero->setCornerRadius(20.);
        hero->setDensity(0.82);

        const auto addHeroLabel =
            [hero](const char* text, double size, int weight) {
                auto* label = hero->addChild<Label>(text);
                label->setFontSize(size);
                label->setWeight(weight);
                label->setWrap(true);
                label->setLayoutHints({.fillWidth = true});

                label->setColor(ColorRecipe{
                    [](const ColorProvider& provider) {
                        const auto& theme = provider.theme();
                        return softGlassColors(
                            theme.palette.value_or(
                                SoftGlassPalette::Boreal),
                            theme.darkMode).navText;
                    }});
            };

        addHeroLabel("NORD TOOLKIT / COMPONENTS", 11, 600);
        addHeroLabel("Interaction with intention.", 36, 600);
        addHeroLabel(
            "Tangible controls. Meaningful feedback.", 20, 600);
        addHeroLabel(
            "Explore the native controls that translate human "
            "intention into software actions through physical "
            "depth, illumination and responsive materials.",
            14, 400);
    }

    const auto controlPanel =
        [controlsRoot, captureMode](
            const char* title,
            const char* description) -> Column* {

            if (captureMode) {
                heading(controlsRoot, title);
                return controlsRoot;
            }

            auto* panel =
                controlsRoot->addChild<FrostedSurface>(
                    FrostedRole::Structural);

            panel->setLayoutHints({.fillWidth = true});
            panel->setMargins(Margins::all(22));
            panel->setSpacing(16.);
            panel->setCornerRadius(16.);

            auto* label = panel->addChild<Label>(title);
            label->setFontSize(24);
            label->setWeight(600);
            label->setWrap(true);

            auto* copy = panel->addChild<Label>(description);
            copy->setWrap(true);
            copy->setLayoutHints({.fillWidth = true});

            return panel;
        };


    page = controlPanel(
        "Buttons",
        "Discrete actions expressed through optical resin, "
        "physical pressure and immediate visual feedback.");
    Row* buttons = row(page);
    buttons->addChild<Button>("Button");
    Button* disabled = buttons->addChild<Button>("Disabled");
    disabled->setEnabled(false);
    buttons->addChild<Button>("With a tool tip")->setToolTip("A tool tip over the button");

    page = controlPanel(
        "Selection controls",
        "Switches, checkboxes and radio buttons communicate "
        "persistent states through depth and illumination.");
    Row* toggles = row(page);
    toggles->addChild<Switch>("Switch")->setChecked(true);
    toggles->addChild<Switch>("Off");
    toggles->addChild<CheckBox>("Check box")->setChecked(true);
    toggles->addChild<CheckBox>("Unchecked");
    Row* radios = row(page);
    for (const char* text : {"First", "Second", "Third"}) {
        RadioButton* radio = radios->addChild<RadioButton>(text);
        radio->setGroup(&m_group);
    }
    static_cast<RadioButton*>(radios->children()[0].get())->setChecked(true);

    Row* unavailable = row(page);

    auto* disabledCheck =
        unavailable->addChild<CheckBox>("Disabled");
    disabledCheck->setEnabled(false);

    auto* disabledRadio =
        unavailable->addChild<RadioButton>("Disabled");
    disabledRadio->setChecked(true);
    disabledRadio->setEnabled(false);

    auto* disabledSwitch =
        unavailable->addChild<Switch>("Disabled");
    disabledSwitch->setEnabled(false);

    page = controlPanel(
        "Linear controls",
        "Continuous and stepped adjustments make numerical "
        "values tangible through position and light.");
    Slider* slider = page->addChild<Slider>();
    slider->setValue(0.4);
    slider->setLayoutHints({.fillWidth = true});
    Slider* stepped = page->addChild<Slider>();
    stepped->setRange(0, 10);
    stepped->setStepSize(1);
    stepped->setStepped(true);
    stepped->setValue(6);
    stepped->setLayoutHints({.fillWidth = true});
    ProgressBar* progress = page->addChild<ProgressBar>();
    progress->setValue(0.65);
    progress->setLayoutHints({.fillWidth = true});
    page = controlPanel(
        "Rotary controls",
        "Physical dials provide compact, precise adjustment "
        "with a natural relationship between rotation and value.");

    Row* dials = row(page);

    auto* knob = dials->addChild<RotaryKnob>();
    knob->setValue(slider->value());

    auto* minimum = dials->addChild<RotaryKnob>();
    minimum->setValue(0.);

    auto* maximum = dials->addChild<RotaryKnob>();
    maximum->setValue(1.);

    auto* unavailableKnob =
        dials->addChild<RotaryKnob>();

    unavailableKnob->setValue(.65);
    unavailableKnob->setEnabled(false);

    progress->setValue(slider->value());

    slider->onMoved = [progress, knob](double value) {
        progress->setValue(value);
        knob->setValue(value);
    };

    knob->onMoved = [progress, slider](double value) {
        progress->setValue(value);
        slider->setValue(value);
    };
    if (!captureMode) {
        page = controlPanel(
            "Activity indicators",
            "Communicate ongoing operations without interrupting "
            "the user's attention.");
    }

    Row* busy = row(page);
    busy->addChild<BusyIndicator>();
    busy->addChild<Label>("Working");


    page = navigationPage;

    if (!captureMode) {
        auto* hero = navigationPage->addChild<FrostedSurface>(
            FrostedRole::Navigation);

        hero->setLayoutHints({.fillWidth = true});
        hero->setMargins(Margins::all(26));
        hero->setSpacing(14.);
        hero->setCornerRadius(20.);
        hero->setDensity(0.82);

        const auto addHeroLabel =
            [hero](const char* text, double size, int weight) {
                auto* label = hero->addChild<Label>(text);
                label->setFontSize(size);
                label->setWeight(weight);
                label->setWrap(true);
                label->setLayoutHints({.fillWidth = true});

                label->setColor(ColorRecipe{
                    [](const ColorProvider& provider) {
                        const auto& theme = provider.theme();
                        return softGlassColors(
                            theme.palette.value_or(
                                SoftGlassPalette::Boreal),
                            theme.darkMode).navText;
                    }});
            };

        addHeroLabel("NORD TOOLKIT / COMPONENTS", 11, 600);
        addHeroLabel("A natural sense of place.", 36, 600);
        addHeroLabel(
            "Clear destinations. Continuous orientation.",
            20, 600);
        addHeroLabel(
            "Navigation should reveal the structure of an "
            "application while helping people understand "
            "where they are and where they can go.",
            14, 400);
    }

    const auto navigationPanel =
        [navigationPage, captureMode](
            const char* title,
            const char* description) -> Column* {

            if (captureMode) {
                heading(navigationPage, title);
                return navigationPage;
            }

            auto* panel =
                navigationPage->addChild<FrostedSurface>(
                    FrostedRole::Structural);

            panel->setLayoutHints({.fillWidth = true});
            panel->setMargins(Margins::all(22));
            panel->setSpacing(16.);
            panel->setCornerRadius(16.);

            auto* label = panel->addChild<Label>(title);
            label->setFontSize(24);
            label->setWeight(600);
            label->setWrap(true);

            auto* copy = panel->addChild<Label>(description);
            copy->setWrap(true);
            copy->setLayoutHints({.fillWidth = true});

            return panel;
        };

    page = navigationPanel(
        "Breadcrumb navigation",
        "Navigate hierarchical information through an "
        "interactive path with contextual destinations.");

    {
        const std::vector<BreadcrumbChoice> vehicleChoices{
            {"vehicle-1182", "Vehicle 1182", {}},
            {"vehicle-1204", "Vehicle 1204", {}},
            {"vehicle-1217", "Vehicle 1217", {}}
        };

        const std::vector<BreadcrumbChoice> routeChoices{
            {"route-101", "Route 101", {}},
            {"route-102", "Route 102", {}},
            {"route-103", "Route 103", {}}
        };

        const std::vector<BreadcrumbChoice> driverChoices{
            {"driver-042", "Driver 042", {}},
            {"driver-057", "Driver 057", {}}
        };

        const std::vector<BreadcrumbChoice> dispatchChildren{
            {"routes", "Routes", routeChoices},
            {"drivers", "Drivers", driverChoices},
            {"fleet", "Fleet", vehicleChoices}
        };

        const std::vector<BreadcrumbChoice> dispatchChoices{
            {"dispatch", "Dispatch", dispatchChildren},
            {"warehouse", "Warehouse", {
                {"receiving", "Receiving", {}},
                {"shipping", "Shipping", {}}
            }},
            {"maintenance", "Maintenance", {
                {"work-orders", "Work Orders", {}},
                {"inspections", "Inspections", {}}
            }}
        };

        const std::vector<BreadcrumbItem> initial{
            {"dashboard", "Dashboard", {}},
            {"operations", "Operations", {}},
            {"dispatch", "Dispatch", dispatchChoices},
            {"fleet", "Fleet", dispatchChildren},
            {"vehicle-1182", "Vehicle 1182", vehicleChoices}
        };

        auto* breadcrumb =
            page->addChild<BreadcrumbView>();

        breadcrumb->setLayoutHints({.fillWidth = true});
        breadcrumb->setPath(initial);

        auto* status =
            page->addChild<Label>("Current location: Vehicle 1182");

        breadcrumb->onNavigatePath =
            [breadcrumb, status](
                size_t index,
                const std::vector<BreadcrumbItem>& selectedPath) {

            auto path = breadcrumb->path();

            if (selectedPath.empty() || index >= path.size())
                return;

            path.resize(index);

            path.insert(
                path.end(),
                selectedPath.begin(),
                selectedPath.end());

            status->setText(
                "Current location: " + path.back().label);

            breadcrumb->setPath(std::move(path));
        };

        auto* reset =
            page->addChild<Button>("Reset path");

        reset->onClicked =
            [breadcrumb, status, initial] {
                breadcrumb->setPath(initial);
                status->setText(
                    "Current location: Vehicle 1182");
            };

    }

    if (!captureMode) {
        page = navigationPanel(
            "Sidebar navigation",
            "Persistent destinations and expandable groups "
            "organize an application's primary workspaces.");

        auto* stage = row(page);
        stage->setLayoutHints({
            .fillWidth = true,
            .preferredHeight = 400.
        });

        auto* sidebar = stage->addChild<Sidebar>();
        sidebar->setLayoutHints({
            .fillHeight = true,
            .preferredWidth = 220.
        });
        sidebar->setMargins(Margins::all(12));
        sidebar->setCornerRadius(16.);

        sidebar->addDestination("Overview", "grid");

        auto* library = sidebar->addGroup("Library");
        library->addDestination("Documents", "folder");
        library->addDestination("Notes", "notebook");
        library->addDestination("Images", "image");

        auto* tools = sidebar->addGroup("Tools");
        tools->addDestination("Search", "search");
        tools->addDestination("Security", "lock");

        auto* destination =
            stage->addChild<FrostedSurface>(
                FrostedRole::Structural);

        destination->setLayoutHints({
            .fillWidth = true,
            .fillHeight = true
        });
        destination->setMargins(Margins::all(20));
        destination->setSpacing(12.);
        destination->setCornerRadius(16.);

        auto* title =
            destination->addChild<Label>("Overview");

        title->setFontSize(24);
        title->setWeight(600);
        title->setWrap(true);

        auto* description = destination->addChild<Label>(
            "Select a destination to explore the sidebar.");

        description->setWrap(true);
        description->setLayoutHints({.fillWidth = true});

        sidebar->onCurrentChanged =
            [title, description](int index) {
                const std::vector<std::string> names{
                    "Overview", "Documents", "Notes",
                    "Images", "Search", "Security"
                };

                if (index < 0 || index >= int(names.size()))
                    return;

                title->setText(names[index]);
                description->setText(
                    "Current workspace: " + names[index]);
            };

        sidebar->setCurrentIndex(0);

        page = navigationPanel(
            "Tab navigation",
            "Switch between related views without leaving "
            "the current workspace.");

        auto* navigationTabs = page->addChild<TabBar>(
            std::vector<std::string>{
                "Overview", "Activity", "Details"
            });

        navigationTabs->setLayoutHints({.fillWidth = true});

        auto* tabStatus =
            page->addChild<Label>("Current view: Overview");

        navigationTabs->onCurrentChanged =
            [tabStatus](int index) {
                const std::vector<std::string> names{
                    "Overview", "Activity", "Details"
                };

                if (index >= 0 && index < int(names.size()))
                    tabStatus->setText(
                        "Current view: " + names[index]);
            };
    }

    page = inputsPage;

    auto* inputsRoot = inputsPage;

    if (!captureMode) {
        auto* hero = inputsRoot->addChild<FrostedSurface>(
            FrostedRole::Navigation);

        hero->setLayoutHints({.fillWidth = true});
        hero->setMargins(Margins::all(26));
        hero->setSpacing(14.);
        hero->setCornerRadius(20.);
        hero->setDensity(0.82);

        const auto addHeroLabel =
            [hero](const char* text, double size, int weight) {
                auto* label = hero->addChild<Label>(text);
                label->setFontSize(size);
                label->setWeight(weight);
                label->setWrap(true);
                label->setLayoutHints({.fillWidth = true});

                label->setColor(ColorRecipe{
                    [](const ColorProvider& provider) {
                        const auto& theme = provider.theme();
                        return softGlassColors(
                            theme.palette.value_or(
                                SoftGlassPalette::Boreal),
                            theme.darkMode).navText;
                    }});
            };

        addHeroLabel("NORD TOOLKIT / COMPONENTS", 11, 600);
        addHeroLabel("Expression and choice.", 36, 600);
        addHeroLabel(
            "Comfortable entry. Clear selection.", 20, 600);
        addHeroLabel(
            "Native input components provide familiar, "
            "responsive ways to enter information, select "
            "options and express intent.",
            14, 400);
    }

    const auto inputPanel =
        [inputsRoot, captureMode](
            const char* title,
            const char* description) -> Column* {

            if (captureMode) {
                heading(inputsRoot, title);
                return inputsRoot;
            }

            auto* panel =
                inputsRoot->addChild<FrostedSurface>(
                    FrostedRole::Structural);

            panel->setLayoutHints({.fillWidth = true});
            panel->setMargins(Margins::all(22));
            panel->setSpacing(16.);
            panel->setCornerRadius(16.);

            auto* label = panel->addChild<Label>(title);
            label->setFontSize(24);
            label->setWeight(600);
            label->setWrap(true);

            auto* copy = panel->addChild<Label>(description);
            copy->setWrap(true);
            copy->setLayoutHints({.fillWidth = true});

            return panel;
        };

    page = inputPanel(
        "Selection inputs",
        "Segmented controls, dropdown menus and tabs present "
        "distinct choices with clearly identifiable active states.");
    Row* choices = row(page);
    choices->addChild<SegmentedControl>(std::vector<std::string>{"Day", "Week", "Month"});
    choices->addChild<ComboBox>(std::vector<std::string>{"Automatic", "Light", "Dark"});
    TabBar* tabs = page->addChild<TabBar>(std::vector<std::string>{"General", "Display", "Sound"});
    tabs->setLayoutHints({.fillWidth = true});

    auto* disabledSegments =
        page->addChild<SegmentedControl>(
            std::vector<std::string>{
                "Day", "Week", "Month"
            });

    disabledSegments->setCurrentIndex(1);
    disabledSegments->setEnabled(false);

    page = surfacesPage;

    if (!captureMode) {
        auto* hero = surfacesPage->addChild<FrostedSurface>(
            FrostedRole::Navigation);

        hero->setLayoutHints({.fillWidth = true});
        hero->setMargins(Margins::all(26));
        hero->setSpacing(14.);
        hero->setCornerRadius(20.);
        hero->setDensity(0.82);

        const auto addHeroLabel =
            [hero](const char* text, double size, int weight) {
                auto* label = hero->addChild<Label>(text);
                label->setFontSize(size);
                label->setWeight(weight);
                label->setWrap(true);
                label->setLayoutHints({.fillWidth = true});

                label->setColor(ColorRecipe{
                    [](const ColorProvider& provider) {
                        const auto& theme = provider.theme();
                        return softGlassColors(
                            theme.palette.value_or(
                                SoftGlassPalette::Boreal),
                            theme.darkMode).navText;
                    }});
            };

        addHeroLabel("NORD TOOLKIT / COMPONENTS", 11, 600);
        addHeroLabel("Spaces with substance.", 36, 600);
        addHeroLabel(
            "Material structure. Comfortable workspaces.",
            20, 600);
        addHeroLabel(
            "SoftGlass surfaces organize information through "
            "physical depth, optical density and meaningful "
            "relationships between interface elements.",
            14, 400);
    }

    const auto surfacePanel =
        [surfacesPage, captureMode](
            const char* title,
            const char* description) -> Column* {

            if (captureMode) {
                heading(surfacesPage, title);
                return surfacesPage;
            }

            auto* panel =
                surfacesPage->addChild<FrostedSurface>(
                    FrostedRole::Structural);

            panel->setLayoutHints({.fillWidth = true});
            panel->setMargins(Margins::all(22));
            panel->setSpacing(16.);
            panel->setCornerRadius(16.);

            auto* label = panel->addChild<Label>(title);
            label->setFontSize(24);
            label->setWeight(600);
            label->setWrap(true);

            auto* copy = panel->addChild<Label>(description);
            copy->setWrap(true);
            copy->setLayoutHints({.fillWidth = true});

            return panel;
        };

    if (!captureMode) {
        page = surfacePanel(
            "Structural surfaces",
            "Group related content into tangible containers "
            "that establish a clear visual hierarchy.");

        auto* examples = page->addChild<ContentGrid>(2, 240.);
        examples->setLayoutHints({.fillWidth = true});

        auto* workspace =
            examples->addChild<FrostedSurface>(
                FrostedRole::Structural);

        workspace->setLayoutHints({.fillWidth = true});
        workspace->setMargins(Margins::all(20));
        workspace->setSpacing(12.);
        workspace->setCornerRadius(16.);

        auto* workspaceTitle =
            workspace->addChild<Label>("Workspace");

        workspaceTitle->setFontSize(20);
        workspaceTitle->setWeight(600);

        auto* workspaceCopy = workspace->addChild<Label>(
            "A structural container for everyday content.");

        workspaceCopy->setWrap(true);
        workspaceCopy->setLayoutHints({.fillWidth = true});

        workspace->addChild<Button>("Open document");

        auto* settings =
            examples->addChild<FrostedSurface>(
                FrostedRole::Structural);

        settings->setLayoutHints({.fillWidth = true});
        settings->setMargins(Margins::all(20));
        settings->setSpacing(12.);
        settings->setCornerRadius(16.);

        auto* settingsTitle =
            settings->addChild<Label>("Preferences");

        settingsTitle->setFontSize(20);
        settingsTitle->setWeight(600);

        settings->addChild<Switch>(
            "Notifications")->setChecked(true);

        settings->addChild<Switch>("Quiet mode");

        page = surfacePanel(
            "Floating surfaces",
            "Elevated containers distinguish contextual tools "
            "from the workspace beneath them.");

        auto* housing =
            page->addChild<FrostedSurface>(
                FrostedRole::Structural);

        housing->setLayoutHints({.fillWidth = true});
        housing->setMargins(Margins::all(12));
        housing->setSpacing(8.);
        housing->setCornerRadius(16.);

        auto* workspaceLabel =
            housing->addChild<Label>("MATERIAL WORKSPACE");

        workspaceLabel->setFontSize(11);
        workspaceLabel->setWeight(600);
        workspaceLabel->setLetterSpacing(1.5);

        auto* materialCanvas =
            housing->addChild<FloatingCanvas>();

        materialCanvas->setLayoutHints({
            .fillWidth = true,
            .preferredHeight = 360.
        });

        auto* floatingArtwork =
            materialCanvas->content()
                ->addChild<SoftGlassArtwork>();

        floatingArtwork->setLayoutHints({
            .fillWidth = true,
            .fillHeight = true
        });

        floatingArtwork->setMaterialDensity(.65);

        auto* inspector =
            materialCanvas->addCollapsiblePanel(
                FloatingAnchor::BottomRight,
                "Quick adjustments");

        inspector->enableAdaptiveContent(280., 300.);
        inspector->setCornerRadius(16.);
        inspector->setDensity(.78);

        auto* floating = inspector->expandedContent();

        floating->setSpacing(12.);


        auto* adjustmentStatus =
            floating->addChild<Label>("Material density: 65%");

        auto* adjustment = floating->addChild<Slider>();
        adjustment->setLayoutHints({.fillWidth = true});
        adjustment->setValue(.65);

        adjustment->onMoved =
            [floatingArtwork, adjustmentStatus](double value) {
                floatingArtwork->setMaterialDensity(value);
                adjustmentStatus->setText(
                    "Material density: " +
                    std::to_string(int(value * 100. + .5)) +
                    "%");
            };

        auto* automatic = floating->addChild<Switch>(
            "Automatic adjustment");

        automatic->setChecked(false);

        automatic->onToggled =
            [floatingArtwork, adjustment, adjustmentStatus](bool enabled) {
                adjustment->setEnabled(!enabled);

                const double value =
                    enabled ? .82 : adjustment->value();

                floatingArtwork->setMaterialDensity(value);

                adjustmentStatus->setText(
                    "Material density: " +
                    std::to_string(int(value * 100. + .5)) +
                    "%" + (enabled ? " (Automatic)" : ""));
            };

        auto* moveInspector =
            floating->addChild<Button>("Move panel");

        moveInspector->onClicked = [inspector] {
            inspector->setAnchor(
                inspector->anchor() ==
                    FloatingAnchor::BottomRight
                    ? FloatingAnchor::TopLeft
                    : FloatingAnchor::BottomRight);
        };
    }

    page = surfacePanel(
        "Feature cards",
        "Combine iconography, descriptive content and "
        "interactive material states into reusable destinations.");

    auto* featureExamples = page->addChild<ContentGrid>(
        2, 180.);

    featureExamples->setLayoutHints({.fillWidth = true});

    featureExamples->addChild<FeatureCard>(
        "folder",
        "Standard card",
        "A reusable navigation destination.");

    auto* selectedCard =
        featureExamples->addChild<FeatureCard>(
            "check",
            "Selected card",
            "An engaged feature or destination.");

    selectedCard->setSelected(true);

    auto* disabledCard =
        featureExamples->addChild<FeatureCard>(
            "info",
            "Unavailable",
            "A disabled feature card.");

    disabledCard->setEnabled(false);

    page = surfacePanel(
        "Dewdrop surfaces",
        "Recessed optical surfaces distinguish editable "
        "fields and selection interfaces from surrounding content.");

    auto* search =
        page->addChild<SearchField>("Search documents");

    search->setLayoutHints({.fillWidth = true});

    auto* disabledField =
        page->addChild<TextField>("Unavailable input");

    disabledField->setEnabled(false);
    disabledField->setLayoutHints({.fillWidth = true});

    Row* drops = row(page);

    drops->addChild<ComboBox>(
        std::vector<std::string>{
            "Boreal", "Arctic", "Tundra", "Aurora"
        });

    auto* disabledDrop =
        drops->addChild<ComboBox>(
            std::vector<std::string>{
                "Unavailable", "Second option"
            });

    disabledDrop->setEnabled(false);

    if (!captureMode) {
        page = surfacePanel(
            "Optical density",
            "Adjust the density of a material surface to "
            "explore different levels of visual separation.");

        auto* sample =
            page->addChild<FrostedSurface>(
                FrostedRole::Navigation);

        sample->setLayoutHints({.fillWidth = true});
        sample->setMargins(Margins::all(24));
        sample->setSpacing(12.);
        sample->setCornerRadius(16.);
        sample->setDensity(.82);

        auto* densityArtwork =
            sample->addChild<SoftGlassArtwork>();

        densityArtwork->setLayoutHints({.fillWidth = true});
        densityArtwork->setMaterialDensity(.82);

        auto* densityStatus =
            page->addChild<Label>("Material density: 82%");

        auto* density = page->addChild<Slider>();
        density->setLayoutHints({.fillWidth = true});
        density->setValue(.82);

        density->onMoved =
            [densityArtwork, densityStatus](double value) {
                densityArtwork->setMaterialDensity(value);

                densityStatus->setText(
                    "Material density: " +
                    std::to_string(int(value * 100. + .5)) +
                    "%");
            };
    }

    auto* dataRoot = dataPage;

    if (!captureMode) {
        auto* hero = dataRoot->addChild<FrostedSurface>(
            FrostedRole::Navigation);

        hero->setLayoutHints({.fillWidth = true});
        hero->setMargins(Margins::all(26));
        hero->setSpacing(14.);
        hero->setCornerRadius(20.);
        hero->setDensity(.82);

        const ColorRecipe foreground{
            [](const ColorProvider& provider) {
                const auto& theme = Theme::current();
                return theme.palette
                    ? softGlassColors(
                        *theme.palette,
                        provider.darkMode()).navText
                    : theme.text;
            }
        };

        const auto editorial = [&](
            const char* text, double size, int weight) {

            auto* label = hero->addChild<Label>(text);
            label->setFontSize(size);
            label->setWeight(weight);
            label->setWrap(true);
            label->setLayoutHints({.fillWidth = true});
            label->setColor(foreground);
            return label;
        };

        editorial("NORD TOOLKIT / COMPONENTS", 11, 600)
            ->setLetterSpacing(2.);

        editorial("Information with structure.", 36, 600);

        editorial(
            "Readable data. Discoverable relationships.",
            20, 600);

        editorial(
            "Explore structured information through native "
            "components designed for comfortable reading, "
            "direct interaction and hierarchical discovery.",
            14, 400);
    }

    const auto dataPanel = [dataRoot, captureMode](
        const char* title,
        const char* description) -> Column* {

        if (captureMode) {
            heading(dataRoot, title);
            return dataRoot;
        }

        auto* panel = dataRoot->addChild<FrostedSurface>(
            FrostedRole::Structural);

        panel->setLayoutHints({.fillWidth = true});
        panel->setMargins(Margins::all(22));
        panel->setSpacing(16.);
        panel->setCornerRadius(16.);

        auto* name = panel->addChild<Label>(title);
        name->setFontSize(24);
        name->setWeight(600);
        name->setWrap(true);

        auto* copy = panel->addChild<Label>(description);
        copy->setWrap(true);
        copy->setLayoutHints({.fillWidth = true});

        return panel;
    };

    page = dataRoot;


    page = dataPanel(
        "Data Grid",
        "Structured records bring text, numerical values, "
        "completion states and contextual actions into a "
        "single interactive surface.");

    {
        auto model = std::make_shared<SimpleDataGridModel>(
            std::vector<DataGridColumn>{
                {"process", "Process", 180, true},
                {"estimated", "Est. (min)", 110, true},
                {"actual", "Actual (min)", 120, true},
                {"complete", "Complete", 100, true},
                {"details", "Details", 140, false}
            });

        model->appendRow({
            {std::string("Ordering metal")},
            {30.0},
            {25.0},
            {true},
            {DataGridLink{"Open record", "ordering"}, false}
        });

        model->appendRow({
            {std::string("Cutting")},
            {45.0},
            {40.0},
            {true},
            {DataGridLink{"Open record", "cutting"}, false}
        });

        model->appendRow({
            {std::string("Bending")},
            {60.0},
            {48.0},
            {false},
            {DataGridLink{"Open record", "bending"}, false}
        });

        model->appendRow({
            {std::string("Welding")},
            {90.0},
            {std::monostate{}},
            {false},
            {DataGridLink{"Open record", "welding"}, false}
        });

        model->appendRow({
            {std::string("Powder coating")},
            {120.0},
            {std::monostate{}},
            {false},
            {DataGridLink{"Open record", "coating"}, false}
        });

        auto* grid = page->addChild<DataGrid>();

        grid->setLayoutHints({.fillWidth = true});
        grid->setModel(model);
        grid->setRowHeight(42);
        grid->setHeaderHeight(42);

        auto* feedback = page->addChild<Label>(
            "Select a cell or activate a linked record.");

        grid->onCellSelected =
            [feedback](DataGridIndex index) {
                feedback->setText(
                    "Selected row " +
                    std::to_string(index.row + 1) +
                    ", column " +
                    std::to_string(index.column + 1));
            };

        grid->onCellActivated =
            [feedback](DataGridIndex index) {
                feedback->setText(
                    "Activated row " +
                    std::to_string(index.row + 1) +
                    ", column " +
                    std::to_string(index.column + 1));
            };

        grid->onLinkActivated =
            [feedback](const DataGridLink& link) {
                feedback->setText(
                    "Linked record: " + link.target);
            };
    }


    page = dataPanel(
        "Nested Data Grid",
        "Explore related records without losing your place. "
        "Linked destinations and breadcrumbs preserve "
        "context throughout a data hierarchy.");

    {
        auto navigator =
            std::make_shared<DataGridRecordNavigator>();

        const auto makeModel = [] {
            return std::make_shared<SimpleDataGridModel>(
                std::vector<DataGridColumn>{
                    {"operation", "Operation", 200, true},
                    {"estimated", "Est. (min)", 110, true,
                        DataGridAlignment::Right,
                        DataGridValueType::Number},
                    {"actual", "Actual (min)", 120, true,
                        DataGridAlignment::Right,
                        DataGridValueType::Number},
                    {"details", "Details", 140, false}
                });
        };

        auto metal = makeModel();

        metal->appendRow({
            {std::string("Ordering metal")},
            {30.}, {25.}, {std::monostate{}}
        });

        metal->appendRow({
            {std::string("Cutting")},
            {45.}, {40.},
            {DataGridLink{"Open record", "cutting"}}
        });

        metal->appendRow({
            {std::string("Bending")},
            {60.}, {48.}, {std::monostate{}}
        });

        metal->appendRow({
            {std::string("Welding")},
            {90.}, {std::monostate{}}, {std::monostate{}}
        });

        auto cutting = makeModel();

        cutting->appendRow({
            {std::string("Machine setup")},
            {10.}, {8.},
            {DataGridLink{"Open record", "setup"}}
        });

        cutting->appendRow({
            {std::string("Cut material")},
            {30.}, {28.}, {std::monostate{}}
        });

        cutting->appendRow({
            {std::string("Inspection")},
            {5.}, {4.}, {std::monostate{}}
        });

        auto setup = makeModel();

        setup->appendRow({
            {std::string("Load material")},
            {5.}, {4.}, {std::monostate{}}
        });

        setup->appendRow({
            {std::string("Configure machine")},
            {3.}, {2.}, {std::monostate{}}
        });

        setup->appendRow({
            {std::string("Test cut")},
            {2.}, {2.}, {std::monostate{}}
        });

        navigator->addRecord({
            "metal", "Metal shop", metal
        });

        navigator->addRecord({
            "cutting", "Cutting", cutting
        });

        navigator->addRecord({
            "setup", "Machine setup", setup
        });

        navigator->openRoot("metal");


        auto* navigation = page->addChild<Row>();
        navigation->setSpacing(8);

        auto* back = navigation->addChild<Button>("Back");
        auto* reset = navigation->addChild<Button>("Reset path");

        auto* breadcrumb =
            navigation->addChild<BreadcrumbView>();

        breadcrumb->setLayoutHints({.fillWidth = true});

        auto* grid = page->addChild<DataGrid>();
        grid->setLayoutHints({.fillWidth = true});
        grid->setRowHeight(42);
        grid->setHeaderHeight(42);

        // The hierarchy represented by this gallery example.
        const auto choicesFor = [](const std::string& id) {
            if (id == "metal") {
                return std::vector<BreadcrumbChoice>{
                    {"cutting", "Cutting", {
                        {"setup", "Machine setup", {}}
                    }}
                };
            }

            if (id == "cutting") {
                return std::vector<BreadcrumbChoice>{
                    {"setup", "Machine setup", {}}
                };
            }

            return std::vector<BreadcrumbChoice>{};
        };

        const auto refresh = [
            navigator, grid, back, breadcrumb, choicesFor
        ] {
            const auto* record = navigator->current();

            if (!record)
                return;

            grid->setModel(record->model);

            const auto ids = navigator->path();
            const auto titles = navigator->breadcrumbTitles();

            std::vector<BreadcrumbItem> path;
            path.reserve(ids.size());

            for (size_t i = 0; i < ids.size(); ++i) {
                path.push_back({
                    ids[i],
                    titles[i],
                    choicesFor(ids[i])
                });
            }

            breadcrumb->setPath(std::move(path));
            back->setEnabled(navigator->canGoBack());
        };

        // Rebuild the navigator from a selected breadcrumb path.
        const auto applyPath = [navigator, refresh](
            const std::vector<std::string>& ids) {

            if (ids.empty() || !navigator->openRoot(ids.front()))
                return;

            for (size_t i = 1; i < ids.size(); ++i) {
                if (!navigator->open(ids[i]))
                    return;
            }

            refresh();
        };

        // Restore the original Metal shop view.
        reset->onClicked = [navigator, refresh] {
            if (navigator->openRoot("metal"))
                refresh();
        };

        // Clicking an existing breadcrumb segment navigates backward.
        breadcrumb->onNavigate = [
            navigator, applyPath
        ](size_t index, const std::string& id) {

            const auto current = navigator->path();

            if (index > current.size())
                return;

            std::vector<std::string> target;

            for (size_t i = 0; i < index; ++i)
                target.push_back(current[i]);

            target.push_back(id);

            applyPath(target);
        };

        // Selecting a nested menu destination navigates to that branch.
        breadcrumb->onNavigatePath = [
            navigator, applyPath
        ](
            size_t index,
            const std::vector<BreadcrumbItem>& selected
        ) {
            if (selected.empty())
                return;

            const auto current = navigator->path();

            std::vector<std::string> target;

            const bool completePath =
                !current.empty() &&
                selected.front().id == current.front();

            if (completePath) {
                for (const auto& item : selected)
                    target.push_back(item.id);
            } else {
                for (size_t i = 0;
                     i < index && i < current.size();
                     ++i) {
                    target.push_back(current[i]);
                }

                // Include the current segment if the menu returned
                // only its descendants rather than the full branch.
                if (index < current.size() &&
                    selected.front().id != current[index]) {
                    target.push_back(current[index]);
                }

                for (const auto& item : selected)
                    target.push_back(item.id);
            }

            applyPath(target);
        };

        grid->onLinkActivated = [
            navigator, refresh
        ](const DataGridLink& link) {
            if (navigator->open(link))
                refresh();
        };

        back->onClicked = [navigator, refresh] {
            if (navigator->goBack())
                refresh();
        };

        refresh();
    }


    page = dataPanel(
        "Tree View",
        "Expandable branches reveal relationships between "
        "records while allowing unrelated information "
        "to remain comfortably out of view.");

    {
        auto model = std::make_shared<TreeModel>();

        model->addNode({
            "manufacturing", "Manufacturing", ""
        });

        model->addNode({
            "metal", "Metal shop", "manufacturing"
        });

        model->addNode({
            "ordering", "Material ordering", "metal"
        });

        model->addNode({
            "cutting", "Cutting", "metal"
        });

        model->addNode({
            "setup", "Machine setup", "cutting"
        });

        model->addNode({
            "inspection", "Inspection", "cutting"
        });

        model->addNode({
            "bending", "Bending", "metal"
        });

        model->addNode({
            "welding", "Welding", "metal"
        });

        model->addNode({
            "coating", "Powder coating", "metal"
        });

        model->addNode({
            "wood", "Wood shop", "manufacturing"
        });

        model->addNode({
            "wood-cutting", "Cutting", "wood"
        });

        model->addNode({
            "fiberglass", "Fiberglass shop",
            "manufacturing"
        });

        model->addNode({
            "molding", "Molding", "fiberglass"
        });

        model->addNode({
            "soft-goods", "Soft goods", "manufacturing"
        });

        auto* tree = page->addChild<TreeView>();

        tree->setLayoutHints({.fillWidth = true});
        tree->setModel(model);

        tree->setExpanded("manufacturing", true);
        tree->setExpanded("metal", true);
        tree->setExpanded("cutting", true);

        tree->setCurrentId("setup");

        auto* status = page->addChild<Label>(
            "Selected: Machine setup");

        tree->onNodeSelected = [model, status](
            const std::string& id) {

            const auto* node = model->node(id);

            status->setText(node
                ? "Selected: " + node->title
                : "No selection");
        };

        tree->onNodeActivated = [model, status](
            const std::string& id) {

            const auto* node = model->node(id);

            if (node)
                status->setText(
                    "Activated: " + node->title);
        };
    }

    page = inputPanel(
        "Text fields",
        "Single-line entry provides a comfortable surface "
        "for names, queries and short values.");
    TextField* field = page->addChild<TextField>();
    field->setPlaceholder("Search");
    field->setLayoutHints({.fillWidth = true});
    if (!captureMode) {
        auto* searchExample =
            page->addChild<SearchField>("Search documents");

        searchExample->setLayoutHints({.fillWidth = true});

        auto* unavailableInput =
            page->addChild<TextField>("Unavailable input");

        unavailableInput->setLayoutHints({.fillWidth = true});
        unavailableInput->setEnabled(false);

        page = inputPanel(
            "Multiline editing",
            "A spacious writing surface for longer passages, "
            "notes and structured textual information.");
    }

    TextArea* area = page->addChild<TextArea>("Notes that run on to a second line\nand a third");
    area->setPlaceholder("Notes");
    area->setPadding(Margins::all(12));
    area->setLayoutHints({.fillWidth = true});

    if (!captureMode) {
        page = inputPanel(
            "Extended text editing",
            "A larger editing surface with floating tools "
            "and caret-aware panel positioning.");

        auto* canvas =
            page->addChild<FloatingCanvas>();

        canvas->setLayoutHints({
            .fillWidth = true,
            .preferredHeight = 520.
        });

        auto* editor = canvas->content()->addChild<TextArea>();

        editor->setLayoutHints({
            .fillWidth = true,
            .fillHeight = true
        });

        editor->setPadding(Margins::all(24));

        std::string manuscript =
            "Chapter One\\n\\n";

        for (int i = 0; i < 20; ++i) {
            manuscript +=
                "The morning came slowly over the water. "
                "Beyond the harbor, the hills were still "
                "covered in a familiar mist.\\n\\n";
        }


        editor->setText(manuscript);

        editor->onCaretGeometryChanged = [editor, canvas] {
            if (!editor->hasFocus())
                return;

            auto caret = editor->caretRectangle();

            const auto position = canvas->mapFromWindow(
                editor->mapToWindow(caret.topLeft()));

            caret.x = position.x;
            caret.y = position.y;

            canvas->setProtectedRect(caret);
        };


        auto* tools =
            canvas->addCollapsiblePanel(
                FloatingAnchor::TopCenter,
                "Tools");

        auto* actions =
            tools->expandedContent()->addChild<Row>();
        actions->setSpacing(4.);

        auto* status =
            canvas->addPanel(FloatingAnchor::BottomRight);

        auto* statusText =
            status->addChild<Label>("Text editor");

        auto* toggle =
            actions->addChild<Button>("Status");

        toggle->onClicked = [status] {
            status->setRequestedVisible(
                !status->requestedVisible());
        };

        auto* position =
            actions->addChild<Button>("Move");

        position->onClicked = [tools] {
            tools->setAnchor(
                tools->anchor() == FloatingAnchor::TopCenter
                    ? FloatingAnchor::BottomCenter
                    : FloatingAnchor::TopCenter);
        };

    }

    auto* feedbackRoot = feedbackPage;

    if (!captureMode) {
        auto* hero = feedbackRoot->addChild<FrostedSurface>(
            FrostedRole::Navigation);

        hero->setLayoutHints({.fillWidth = true});
        hero->setMargins(Margins::all(26));
        hero->setSpacing(14.);
        hero->setCornerRadius(20.);
        hero->setDensity(.82);

        const ColorRecipe foreground{
            [](const ColorProvider& provider) {
                const auto& theme = Theme::current();
                return theme.palette
                    ? softGlassColors(
                        *theme.palette,
                        provider.darkMode()).navText
                    : theme.text;
            }
        };

        const auto editorial = [&](
            const char* text, double size, int weight) {

            auto* label = hero->addChild<Label>(text);
            label->setFontSize(size);
            label->setWeight(weight);
            label->setWrap(true);
            label->setLayoutHints({.fillWidth = true});
            label->setColor(foreground);
            return label;
        };

        editorial("NORD TOOLKIT / COMPONENTS", 11, 600)
            ->setLetterSpacing(2.);

        editorial("Confidence in every action.", 36, 600);

        editorial(
            "Considered interruptions. Clear outcomes.",
            20, 600);

        editorial(
            "Communicate important decisions, contextual "
            "actions and system responses without disrupting "
            "the natural flow of a task.",
            14, 400);
    }

    const auto feedbackPanel = [feedbackRoot, captureMode](
        const char* title,
        const char* description) -> Column* {

        if (captureMode) {
            heading(feedbackRoot, title);
            return feedbackRoot;
        }

        auto* panel = feedbackRoot->addChild<FrostedSurface>(
            FrostedRole::Structural);

        panel->setLayoutHints({.fillWidth = true});
        panel->setMargins(Margins::all(22));
        panel->setSpacing(16.);
        panel->setCornerRadius(16.);

        auto* name = panel->addChild<Label>(title);
        name->setFontSize(24);
        name->setWeight(600);
        name->setWrap(true);

        auto* copy = panel->addChild<Label>(description);
        copy->setWrap(true);
        copy->setLayoutHints({.fillWidth = true});

        return panel;
    };

    page = feedbackRoot;


    page = feedbackPanel(
        "Dialogs",
        "Present important information and request explicit "
        "decisions when an action warrants additional attention.");
    Row* dialogs = row(page);
    Button* confirmButton = dialogs->addChild<Button>("Confirm dialog");
    confirmButton->onClicked = [this] {
        m_confirm = std::make_unique<ConfirmDialog>(&m_window, "Move the file to the trash?",
                                                    "It can be put back from the trash later.");
        m_confirm->setConfirmText("Move to Trash");
        m_confirm->show();
    };
    Button* detailsButton = dialogs->addChild<Button>("Dialog window");
    detailsButton->onClicked = [this] {
        m_details = std::make_unique<DialogWindow>(&m_window, "Network details", 360);
        auto content = std::make_unique<Column>();
        content->setSpacing(8);
        for (const char* line : {"Address 192.168.1.20", "Gateway 192.168.1.1", "DNS 1.1.1.1"})
            content->addChild<Label>(line);
        m_details->setContentView(std::move(content));
        m_details->show();
    };


    // Contextual menu demonstration.

    page = feedbackPanel(
        "Contextual menus",
        "Keep relevant actions close to the task through "
        "hierarchical menus, recognizable glyphs, keyboard "
        "shortcuts and distinguishable selection states.");

    auto* menuRow = row(page);

    auto* menuButton =
        menuRow->addChild<Button>("Open menu");

    auto* menuResult =
        menuRow->addChild<Label>("Choose an action");

    auto contextMenu = std::make_shared<Menu>();

    const auto openItem = contextMenu->addItem(
        "Open document",
        [menuResult] {
            menuResult->setText("Open selected");
        },
        "Ctrl+O");

    contextMenu->setItemGlyph(openItem, "folder");

    contextMenu->addItem(
        "Save document",
        [menuResult] {
            menuResult->setText("Save selected");
        },
        "Ctrl+S");

    contextMenu->addSeparator();

    const auto checkedItem =
        contextMenu->addItem(
            "Word wrap",
            [menuResult] {
                menuResult->setText("Word wrap selected");
            });

    contextMenu->setItemChecked(checkedItem, true);

    auto* submenu =
        contextMenu->addSubmenu("Export as");

    submenu->addItem(
        "Plain text",
        [menuResult] {
            menuResult->setText("Plain text selected");
        });

    submenu->addItem(
        "Rich text",
        [menuResult] {
            menuResult->setText("Rich text selected");
        });

    const auto disabledItem =
        contextMenu->addItem("Unavailable", [] {});

    contextMenu->setItemEnabled(disabledItem, false);

    menuButton->onClicked = [menuButton, contextMenu] {
        contextMenu->popupFor(menuButton);
    };

    page = motionPage;

    if (!captureMode) {
        const auto editorial =
            [](Column* parent, const std::string& text,
               double size, int weight = 400) {
                auto* label = parent->addChild<Label>(text);
                label->setFontSize(size);
                label->setWeight(weight);
                label->setWrap(true);
                label->setLayoutHints({.fillWidth = true});
                return label;
            };

        auto* hero = page->addChild<FrostedSurface>(
            FrostedRole::Navigation);

        hero->setLayoutHints({.fillWidth = true});
        hero->setMargins(Margins::all(26));
        hero->setSpacing(14.);
        hero->setCornerRadius(20.);
        hero->setDensity(0.82);

        const ColorRecipe foreground{
            [](const ColorProvider& provider) {
                const auto& theme = Theme::current();
                return theme.palette
                    ? softGlassColors(
                        *theme.palette,
                        provider.darkMode()).navText
                    : theme.text;
            }
        };

        auto* eyebrow = editorial(
            hero, "THE SOFTGLASS DESIGN LANGUAGE", 11, 600);
        eyebrow->setLetterSpacing(2.);
        eyebrow->setColor(foreground);

        editorial(hero, "Movement with meaning.", 36, 600)
            ->setColor(foreground);

        editorial(hero,
            "Physical continuity. Responsive material. Human comfort.",
            20, 600)->setColor(foreground);

        editorial(hero,
            "Motion reveals relationships between objects, "
            "communicates changes in state and preserves a sense "
            "of place. Every transition should serve the experience.",
            14)->setColor(foreground);

        hero->addChild<SoftGlassArtwork>()
            ->setLayoutHints({.fillWidth = true});

        editorial(page, "The principles of motion", 26, 600);

        const auto principle =
            [&](const char* number, const char* title,
                const char* statement, const char* description) {
                auto* panel = page->addChild<FrostedSurface>(
                    FrostedRole::Structural);

                panel->setLayoutHints({.fillWidth = true});
                panel->setMargins(Margins::all(22));
                panel->setSpacing(10.);
                panel->setCornerRadius(16.);

                editorial(panel, number, 11, 600)
                    ->setLetterSpacing(2.);
                editorial(panel, title, 24, 600);
                editorial(panel, statement, 17, 600);
                editorial(panel, description, 14);
            };

        principle("01 / CONTINUITY",
            "Objects retain their identity.",
            "Movement connects one state to another.",
            "Surfaces should move, expand and settle naturally "
            "rather than disappearing and reappearing without context.");

        principle("02 / RESPONSIVENESS",
            "Interaction has a physical response.",
            "Material responds to intention.",
            "Pressure, depth and illumination provide immediate "
            "feedback, while transitions establish the resulting state.");

        principle("03 / RHYTHM",
            "Movement has a natural cadence.",
            "Timing reflects the purpose of an interaction.",
            "Acceleration and deceleration create comfortable "
            "transitions without unnecessarily delaying the task.");

        principle("04 / ACCESSIBILITY",
            "Comfort takes precedence.",
            "Motion is useful, never mandatory.",
            "Reduced-motion experiences should communicate the "
            "same information without unnecessary spatial movement.");

        auto* screensaver = page->addChild<FrostedSurface>(
            FrostedRole::Structural);

        screensaver->setLayoutHints({.fillWidth = true});
        screensaver->setMargins(Margins::all(22));
        screensaver->setSpacing(14.);
        screensaver->setCornerRadius(16.);

        editorial(screensaver, "SYSTEM EXPERIENCE", 11, 600)
            ->setLetterSpacing(2.);

        editorial(screensaver, "Wallpaper & Screensaver", 26, 600);

        editorial(screensaver,
            "The SoftGlass landscape extends beyond the desktop. "
            "When the session locks, its layered terrain becomes "
            "an immersive environment, returning naturally to "
            "the desktop upon authentication.", 14);

        screensaver->addChild<SoftGlassArtwork>()
            ->setLayoutHints({.fillWidth = true});

        auto* screensaverActions = row(screensaver);
        auto* screensaverButton =
            screensaverActions->addChild<Button>(
                "Start screensaver and lock");

        screensaverButton->setEnabled(false);

        auto* screensaverStatus = editorial(screensaver,
            "Requires the NordOS session service.", 13);

        screensaverStatus->setRecessed(true);

#if !defined(NORD_TOOLKIT_PORTABLE_ONLY)
        const char* transport =
            std::getenv("NORD_USER_API_CHANNEL");

        if (transport &&
            std::string_view(transport) == "stdin-seqpacket-v1") {

            m_sessionApi =
                std::make_unique<nord::base::UserApiClient>(
                    "org.nordos.toolkit-gallery");

            screensaverButton->setEnabled(true);
            screensaverStatus->setText(
                "Experience the SoftGlass lock screen.");

            screensaverButton->onClicked =
                [this, screensaverButton, screensaverStatus] {
                    screensaverButton->setEnabled(false);
                    screensaverStatus->setText(
                        "Requesting session lock...");

                    const bool started = m_sessionApi->request(
                        "session.lock", {},
                        [screensaverButton, screensaverStatus](
                            nord::base::UserApiClient::Result result) {
                            screensaverButton->setEnabled(true);
                            screensaverStatus->setText(
                                result.ok
                                    ? "Session lock requested."
                                    : result.error);
                        });

                    if (!started) {
                        screensaverButton->setEnabled(true);
                        screensaverStatus->setText(
                            "Session service unavailable.");
                    }
                };
        }
#endif

        editorial(page, "Motion laboratory", 26, 600);
        editorial(page,
            "Explore the relationship between movement, optical "
            "materials and the Toolkit animation engine.", 14);
    }


    if (!captureMode) {
        auto* preferences = row(page);

        preferences->addChild<Label>("Motion preference")
            ->setWeight(600);

        preferences->addStretch();

        auto* preference =
            preferences->addChild<SegmentedControl>(
                std::vector<std::string>{
                    "Full motion", "Reduced motion"});

        preference->setCurrentIndex(
            Theme::current().reduceMotion ? 1 : 0);

        m_galleryReducedMotion =
            Theme::current().reduceMotion;

        std::vector<MotionSample*> samples;

        const auto addSample =
            [&](const char* title,
                const char* description,
                const char* action,
                MotionSample::Kind kind) {

                auto* panel = page->addChild<FrostedSurface>(
                    FrostedRole::Structural);

                panel->setLayoutHints({.fillWidth = true});
                panel->setMargins(Margins::all(22));
                panel->setSpacing(14.);
                panel->setCornerRadius(16.);

                auto* label = panel->addChild<Label>(title);
                label->setFontSize(24);
                label->setWeight(600);
                label->setWrap(true);

                auto* copy =
                    panel->addChild<Label>(description);

                copy->setWrap(true);
                copy->setLayoutHints({.fillWidth = true});

                auto* sample =
                    panel->addChild<MotionSample>(
                        &m_window, kind);

                sample->setLayoutHints({.fillWidth = true});
                sample->setReducedMotion(
                    Theme::current().reduceMotion);

                samples.push_back(sample);

                auto* actions = row(panel);
                auto* button =
                    actions->addChild<Button>(action);

                button->onClicked = [sample] {
                    sample->activate();
                };

                return panel;
            };

        addSample(
            "Spatial continuity",
            "A single optical body expands into a larger "
            "surface while preserving its visual identity.",
            "Expand / collapse",
            MotionSample::Kind::Continuity);

        addSample(
            "Optical response",
            "Illumination develops inside the material "
            "as its state changes.",
            "Toggle illumination",
            MotionSample::Kind::Illumination);

        auto* easingPanel = addSample(
            "Natural acceleration",
            "Four objects travel the same distance in "
            "650 milliseconds using different easing curves.",
            "Compare easing",
            MotionSample::Kind::Easing);

        auto* legend = easingPanel->addChild<Label>(
            "Top to bottom: Linear / Ease out / "
            "Ease in-out / Ease in");

        legend->setWrap(true);
        legend->setRecessed(true);

        addSample(
            "Material compression",
            "The optical body settles into its housing "
            "as pressure increases. Depth and illumination "
            "communicate the change in state.",
            "Compress / release",
            MotionSample::Kind::Compression);

        preference->onCurrentChanged =
            [this, samples](int index) {
                m_galleryReducedMotion = index == 1;

                if (m_galleryReducedMotion)
                    m_motion.stop();
                for (auto* sample : samples)
                    sample->setReducedMotion(index == 1);
            };
    }


    if (!captureMode) {
        auto* panel = page->addChild<FrostedSurface>(
            FrostedRole::Structural);

        panel->setLayoutHints({.fillWidth = true});
        panel->setMargins(Margins::all(22));
        panel->setSpacing(14.);
        panel->setCornerRadius(16.);

        auto* title = panel->addChild<Label>(
            "Layer choreography");
        title->setFontSize(24);
        title->setWeight(600);
        title->setWrap(true);

        auto* description = panel->addChild<Label>(
            "A complete material surface moves, scales and "
            "changes opacity as a single composited texture. "
            "Its contents retain their spatial relationships.");

        description->setWrap(true);
        description->setLayoutHints({.fillWidth = true});

        auto* housing = panel->addChild<FrostedSurface>(
            FrostedRole::Structural);

        housing->setLayoutHints({.fillWidth = true});
        housing->setMargins(Margins::all(24));
        housing->setCornerRadius(16.);
        housing->setDensity(0.55);
        housing->setClipsChildren(true);
        housing->setChildClipRadius(16.);

        auto* stage = row(housing);

        auto* card = stage->addChild<FrostedSurface>(
            FrostedRole::Structural);

        card->setMargins(Margins::all(18));
        card->setSpacing(12.);
        card->setCornerRadius(16.);
        card->setLayered(true);

        auto* contents = row(card);

        auto* tile =
            contents->addChild<OpticalIconTile>("folder");

        tile->setIllumination(0.65);

        auto* copy = contents->addChild<Column>();
        copy->setSpacing(6.);

        auto* name = copy->addChild<Label>("Documents");
        name->setFontSize(18);
        name->setWeight(600);

        copy->addChild<Label>("Composited surface")
            ->setRecessed(true);

        stage->addStretch();

        auto* actions = row(panel);
        auto* animate =
            actions->addChild<Button>("Animate layer");

        m_motion.setDuration(
            std::chrono::milliseconds(600));
        m_motion.setEasing(Animation::Easing::InOutCubic);
        m_motion.setLoops(2);
        m_motion.setAlternating(true);

        m_motion.onUpdate = [card, housing](double value) {
            const double travel = std::max(
                0., housing->localRect().width -
                    card->localRect().width - 48.);

            card->setTransform({
                {travel * value, 0},
                1. - 0.1 * value});

            card->setOpacity(1. - 0.35 * value);
        };

        animate->onClicked = [this, card] {
            if (m_galleryReducedMotion ||
                Theme::current().reduceMotion) {
                m_motion.stop();
                card->setTransform({{0, 0}, 1.});
                card->setOpacity(
                    card->opacity() > 0.9 ? 0.65 : 1.);
                return;
            }

            m_motion.start();
        };

        auto* note = panel->addChild<Label>(
            "Translation, scale and opacity are applied "
            "to the entire layer without repainting its contents.");

        note->setWrap(true);
        note->setRecessed(true);
    } else {
    heading(page, "Layers");
    Row* layers = row(page);
    Button* animate = layers->addChild<Button>("Animate");
    // Slides, shrinks and fades as one texture, without repainting.
    Row* card = layers->addChild<Row>();
    card->setSpacing(Theme::current().mediumSpacing);
    card->addChild<ThemeIcon>("folder", 32);
    card->addChild<Label>("Moves as one texture");
    m_motion.setDuration(std::chrono::milliseconds(600));
    m_motion.setEasing(Animation::Easing::InOutCubic);
    m_motion.setLoops(2);
    m_motion.setAlternating(true);
    m_motion.onUpdate = [card](double value) {
        card->setTransform({{160 * value, 0}, 1 - 0.1 * value});
        card->setOpacity(1 - 0.4 * value);
    };
    animate->onClicked = [this] { m_motion.start(); };


    }

    page = iconsPage;

    if (!captureMode) {
        const auto editorial =
            [](Column* parent, const std::string& text,
               double size, int weight = 400) {
                auto* label = parent->addChild<Label>(text);
                label->setFontSize(size);
                label->setWeight(weight);
                label->setWrap(true);
                label->setLayoutHints({.fillWidth = true});
                return label;
            };

        const auto panel = [&](Column* parent) {
            auto* surface =
                parent->addChild<FrostedSurface>(
                    FrostedRole::Structural);

            surface->setLayoutHints({.fillWidth = true});
            surface->setMargins(Margins::all(22));
            surface->setSpacing(14.);
            surface->setCornerRadius(16.);
            return surface;
        };

        // Editorial introduction.

        auto* hero =
            page->addChild<FrostedSurface>(
                FrostedRole::Navigation);

        hero->setLayoutHints({.fillWidth = true});
        hero->setMargins(Margins::all(26));
        hero->setSpacing(14.);
        hero->setCornerRadius(20.);
        hero->setDensity(0.82);

        const ColorRecipe heroForeground{
            [](const ColorProvider& provider) {
                const auto& theme = Theme::current();

                return theme.palette
                    ? softGlassColors(
                        *theme.palette,
                        provider.darkMode()).navText
                    : theme.text;
            }
        };

        auto* eyebrow = editorial(
            hero, "THE SOFTGLASS DESIGN LANGUAGE", 11, 600);

        eyebrow->setLetterSpacing(2.);
        eyebrow->setColor(heroForeground);

        editorial(hero,
            "Symbols with substance.", 36, 600)
            ->setColor(heroForeground);

        editorial(hero,
            "Recognizable forms. Tangible depth. Meaningful light.",
            20, 600)->setColor(heroForeground);

        editorial(hero,
            "SoftGlass iconography brings familiar symbols into "
            "the physical language of optical resin. Sculpted "
            "geometry, engraving and internal illumination "
            "communicate purpose and interaction.",
            14)->setColor(heroForeground);

        auto* heroArtwork =
            hero->addChild<ContentGrid>(5, 72., 72.);

        heroArtwork->setLayoutHints({.fillWidth = true});

        for (const char* name : {
                "search", "folder", "lock", "check",
                "network-wireless-connected-100"}) {
            auto* tile =
                heroArtwork->addChild<OpticalIconTile>(name);
            tile->setIllumination(0.8);
        }

        editorial(page, "Optical treatments", 26, 600);

        auto* treatments = panel(page);

        editorial(treatments, "01 / FLAT", 11, 600);
        editorial(treatments, "Clarity without material depth.",
                  20, 600);

        editorial(treatments,
            "Flat glyphs communicate information directly. "
            "Use them where a physical surface is unnecessary.",
            14);

        auto* flat = row(treatments);

        for (const char* name : {
                "search", "folder", "lock", "check",
                "network-wireless-connected-100"})
            flat->addChild<Icon>(name, 40.);

        editorial(treatments, "02 / ENGRAVED", 11, 600);
        editorial(treatments, "Carved into the optical body.",
                  20, 600);

        editorial(treatments,
            "Directional shadows and polished cavity edges "
            "integrate the glyph into its surrounding material.",
            14);

        auto* engraved =
            treatments->addChild<ContentGrid>(5, 72., 72.);

        engraved->setLayoutHints({.fillWidth = true});

        for (const char* name : {
                "search", "folder", "lock", "check",
                "network-wireless-connected-100"})
            engraved->addChild<OpticalIconTile>(name);

        editorial(treatments, "03 / ILLUMINATED", 11, 600);
        editorial(treatments, "Light from within.", 20, 600);

        editorial(treatments,
            "Emission illuminates both the engraved symbol "
            "and its surrounding resin. Use illumination to "
            "communicate meaningful states and changing values.",
            14);

        auto* illuminated =
            treatments->addChild<ContentGrid>(5, 72., 72.);

        illuminated->setLayoutHints({.fillWidth = true});

        std::vector<OpticalIconTile*> illuminatedTiles;

        for (const char* name : {
                "search", "folder", "lock", "check",
                "network-wireless-connected-100"}) {
            auto* tile =
                illuminated->addChild<OpticalIconTile>(name);

            tile->setIllumination(0.8);
            illuminatedTiles.push_back(tile);
        }

        auto* modes =
            treatments->addChild<SegmentedControl>(
                std::vector<std::string>{
                    "Off", "Low", "Medium", "High", "Full"
                });

        modes->setLayoutHints({.fillWidth = true});
        modes->setCurrentIndex(3);

        modes->onCurrentChanged =
            [illuminatedTiles](int index) {
                const double levels[] = {
                    0., 0.25, 0.5, 0.8, 1.
                };

                if (index < 0 || index >= 5)
                    return;

                for (auto* tile : illuminatedTiles)
                    tile->setIllumination(levels[index]);
            };

        // Size reference.

        editorial(page, "Scale and legibility", 26, 600);

        auto* scalePanel = panel(page);

        editorial(scalePanel,
            "Recognizable at every scale.", 20, 600);

        editorial(scalePanel,
            "Compare flat and engraved glyphs at common "
            "interface sizes.", 14);

        for (double size : {16., 24., 32., 48.}) {
            editorial(scalePanel,
                std::to_string(int(size)) + " px", 14, 600);

            for (bool recessed : {false, true}) {
                auto* samples = row(scalePanel);

                auto* label = samples->addChild<Label>(
                    recessed ? "Engraved" : "Flat");

                label->setLayoutHints({
                    .preferredWidth = 90.
                });

                for (const char* name : {
                        "search", "folder", "lock", "check",
                        "network-wireless-connected-100"}) {
                    auto* icon =
                        samples->addChild<Icon>(name, size);

                    icon->setRecessed(recessed);
                }
            }
        }

        // Complete bundled glyph reference.

        editorial(page, "The SoftGlass glyph library", 26, 600);

        editorial(page,
            "49 native interface glyphs, organized by purpose. "
            "Each identifier can be used directly with the "
            "Nord Toolkit Icon component.", 14);

        const auto family =
            [&](const char* title,
                std::initializer_list<const char*> names) {
                auto* section = panel(page);

                editorial(section, title, 22, 600);

                auto* grid =
                    section->addChild<ContentGrid>(
                        5, 132., 160.);

                grid->setLayoutHints({.fillWidth = true});

                for (const char* name : names) {
                    auto* cell = grid->addChild<Column>();

                    cell->setSpacing(8.);
                    cell->setLayoutHints({.fillWidth = true});

                    cell->addChild<OpticalIconTile>(name);

                    editorial(cell, name, 11);
                }
            };

        family("General actions", {
            "search", "check", "close", "clear",
            "refresh", "info", "star"
        });

        family("Navigation", {
            "angle-right", "chevron-left", "chevron-right",
            "chevron-up", "chevron-down", "sidebar",
            "chevron-left-small", "chevron-right-small",
            "chevron-up-small", "chevron-down-small"
        });

        family("Window management", {
            "window-add", "window-close", "window-menu",
            "window-minimize", "window-maximize",
            "window-restore", "window-control-close",
            "window-control-minimize",
            "window-control-maximize",
            "window-control-restore"
        });

        family("Files and organization", {
            "folder", "file", "book", "notebook",
            "feather", "image", "grid", "list"
        });

        family("Media and applications", {
            "audio-volume-zero", "audio-volume-high",
            "nord-category-apps", "nord-category-music",
            "nord-category-videos"
        });

        family("Connectivity and security", {
            "globe", "lock", "network-vpn",
            "network-wireless-connected-00",
            "network-wireless-connected-33",
            "network-wireless-connected-66",
            "network-wireless-connected-100",
            "network-wireless-disabled",
            "network-wireless-hotspot"
        });

        editorial(page, "Application and system icons", 26, 600);

        editorial(page,
            "ThemeIcon supports external icon themes for "
            "application artwork and system resources. These "
            "are distinct from the bundled SoftGlass glyphs.",
            14);
    }

    // Retain the original compact samples for capture mode.

    if (captureMode) {
        heading(page, "Icons");

        Row* glyphs = row(page);

        for (const char* name : {
                "check", "chevron-down", "chevron-right",
                "close", "search", "refresh", "info",
                "lock", "folder",
                "network-wireless-connected-100"})
            glyphs->addChild<Icon>(name, 16);
    }

    Row* themeIcons = row(page);

    for (const char* name : {
            "system-file-manager", "utilities-terminal",
            "preferences-system", "folder",
            "folder-documents", "user-trash"})
        themeIcons->addChild<ThemeIcon>(name, 32);

    auto* overviewScroll =
        root->contentPane()->addChild<ScrollView>();

    overviewScroll->setLayoutHints({
        .fillWidth = true,
        .fillHeight = true
    });

    overviewScroll->setRevealFocusedChild(true);

    auto* overviewLayout =
        overviewScroll->setContent<ConstrainedColumn>(960.);

    auto* about = overviewLayout->content();

    about->setMargins(Margins::all(24));
    about->setSpacing(20);

    // Overview: the Gallery's visual identity and launch page.

    auto* hero = about->addChild<FrostedSurface>(
        FrostedRole::Navigation);

    hero->setLayoutHints({.fillWidth = true});
    hero->setMargins(Margins::all(24));
    hero->setSpacing(12);
    hero->setCornerRadius(20.);
    hero->setDensity(.82);

    const ColorRecipe heroForeground{
        [](const ColorProvider& provider) {
            const auto& theme = provider.theme();

            if (!theme.palette)
                return theme.text;

            return softGlassColors(
                *theme.palette, theme.darkMode).navText;
        }
    };

    auto* brand = hero->addChild<Label>("NORD SOFTWARE");
    brand->setColor(heroForeground);
    brand->setFontSize(11);
    brand->setLetterSpacing(2.);
    brand->setWeight(600);

    auto* title = hero->addChild<Label>("Nord Toolkit");
    title->setColor(heroForeground);
    title->setFontSize(36);
    title->setWeight(600);
    title->setWrap(true);

    auto* statement = hero->addChild<Label>(
        "Thoughtfully designed. Naturally intuitive.");
    statement->setColor(heroForeground);

    statement->setFontSize(20);
    statement->setWeight(600);
    statement->setWrap(true);

    auto* introduction = hero->addChild<Label>(
        "A native foundation for purposeful computing. "
        "Discover the materials, components and principles "
        "that define Nord Software.");
    introduction->setColor(heroForeground);

    introduction->setWrap(true);
    introduction->setLayoutHints({.fillWidth = true});

    auto* artwork = hero->addChild<SoftGlassArtwork>();
    artwork->setLayoutHints({.fillWidth = true});

    heading(about, "Explore the Toolkit");

    auto* launchGrid = about->addChild<ContentGrid>(2, 260.);
    launchGrid->setLayoutHints({.fillWidth = true});

    const auto addLaunchCard = [&](
        const char* name,
        const char* description,
        const char* icon,
        int destination)
    {
        auto* card = launchGrid->addChild<FeatureCard>(
            icon, name, description);

        card->onActivated = [this, destination] {
            m_header->setCurrentIndex(destination);
        };
    };

    addLaunchCard(
        "Foundations",
        "Discover our materials and visual language.",
        "info", SoftGlass);

    addLaunchCard(
        "Components",
        "Explore native interface building blocks.",
        "folder", Controls);


    addLaunchCard(
        "Design Philosophy",
        "Discover the principles behind purposeful computing.",
        "book", DesignPhilosophy);

    addLaunchCard(
        "Nord Software",
        "Meet the project and explore our open-source work.",
        "info", Credits);

    auto* philosophyScroll =
        root->contentPane()->addChild<ScrollView>();

    philosophyScroll->setLayoutHints({
        .fillWidth = true,
        .fillHeight = true
    });

    philosophyScroll->setRevealFocusedChild(true);

    auto* philosophyLayout =
        philosophyScroll->setContent<ConstrainedColumn>(960.);

    auto* philosophy = philosophyLayout->content();

    philosophy->setMargins(Margins::all(24));
    philosophy->setSpacing(20);

    scrollPages.push_back(philosophyScroll);
    contentPages.push_back(philosophy);

    routes[DesignPhilosophy] = philosophyScroll;

    auto* philosophyHero =
        philosophy->addChild<FrostedSurface>(
            FrostedRole::Navigation);

    philosophyHero->setLayoutHints({.fillWidth = true});
    philosophyHero->setMargins(Margins::all(28));
    philosophyHero->setSpacing(14);
    philosophyHero->setCornerRadius(20.);
    philosophyHero->setDensity(.82);

    const auto addEditorialLabel = [](
        Column* parent,
        const char* content,
        double size,
        int weight)
    {
        auto* label = parent->addChild<Label>(content);
        label->setFontSize(size);
        label->setWeight(weight);
        label->setWrap(true);
        label->setLayoutHints({.fillWidth = true});
        return label;
    };

    auto* philosophyBrand = addEditorialLabel(
        philosophyHero, "THE NORD SOFTWARE PHILOSOPHY", 11., 600);

    philosophyBrand->setLetterSpacing(2.);
    philosophyBrand->setColor(heroForeground);

    addEditorialLabel(
        philosophyHero,
        "Computing with purpose.",
        36., 600)->setColor(heroForeground);

    addEditorialLabel(
        philosophyHero,
        "Technology should complement human intention, "
        "not compete with it.",
        20., 600)->setColor(heroForeground);

    addEditorialLabel(
        philosophyHero,
        "We believe computing should feel natural, "
        "considered and dependable. SoftGlass expresses "
        "that belief through tactile materials, meaningful "
        "interaction and an emphasis on human comfort.",
        14., 400)->setColor(heroForeground);

    auto* philosophyArtwork =
        philosophyHero->addChild<SoftGlassArtwork>();

    philosophyArtwork->setLayoutHints({.fillWidth = true});

    addEditorialLabel(
        philosophy, "Our guiding principles", 26., 600);

    const auto addPrinciple = [&](
        int illustration,
        const char* number,
        const char* name,
        const char* statement,
        const char* description)
    {
        auto* panel =
            philosophy->addChild<FrostedSurface>(
                FrostedRole::Structural);

        panel->setLayoutHints({.fillWidth = true});
        panel->setMargins(Margins::all(22));
        panel->setSpacing(10);
        panel->setCornerRadius(16.);

        auto* composition = panel->addChild<Row>();
        composition->setSpacing(24.);
        composition->setLayoutHints({.fillWidth = true});

        const auto addArtwork = [&] {
            auto* artwork =
                composition->addChild<PrincipleArtwork>(
                    illustration);

            artwork->setLayoutHints({
                .preferredWidth = 220.
            });
        };

        if (illustration % 2 == 0)
            addArtwork();

        auto* copy = composition->addChild<Column>();
        copy->setSpacing(10.);
        copy->setLayoutHints({.fillWidth = true});

        auto* numberLabel =
            addEditorialLabel(copy, number, 11., 600);

        numberLabel->setLetterSpacing(2.);

        addEditorialLabel(copy, name, 24., 600);
        addEditorialLabel(copy, statement, 17., 600);
        addEditorialLabel(copy, description, 14., 400);

        if (illustration % 2 != 0)
            addArtwork();
    };

    addPrinciple(
        1,
        "PRINCIPLE 01",
        "Purposeful computing",
        "The task comes first.",
        "Every interface should serve a clear purpose. "
        "Tools should support the work being done rather "
        "than demand attention for their own sake.");

    addPrinciple(
        2,
        "PRINCIPLE 02",
        "Material authenticity",
        "Digital objects should feel tangible.",
        "Layered resin, engraved details, optical depth "
        "and carefully considered surfaces establish "
        "a coherent physical language.");

    addPrinciple(
        3,
        "PRINCIPLE 03",
        "Meaningful illumination",
        "Light communicates.",
        "Illumination reveals interaction, focus and state. "
        "It should reinforce understanding rather than "
        "exist purely as decoration.");

    addPrinciple(
        4,
        "PRINCIPLE 04",
        "Natural accessibility",
        "Clarity is fundamental.",
        "Legible typography, distinguishable states, "
        "keyboard navigation and adaptable appearances "
        "should be integral to the interface from the beginning.");

    addPrinciple(
        5,
        "PRINCIPLE 05",
        "Human comfort",
        "Comfort is a function, not a decoration.",
        "Rich materials, generous proportions, thoughtful "
        "illumination and responsive interactions should "
        "create an inviting computing experience. Neither "
        "ornamentation nor minimalism is an objective "
        "in itself.");

    heading(philosophy, "From philosophy to practice");

    auto* exploreMaterials =
        philosophy->addChild<FeatureCard>(
            "folder",
            "Explore SoftGlass",
            "Discover how these principles become "
            "materials, surfaces and interactive controls.");

    exploreMaterials->setLayoutHints({.fillWidth = true});

    exploreMaterials->onActivated = [this] {
        m_header->setCurrentIndex(SoftGlass);
    };

    auto* appearancePage = makePage(&routes[Appearance]);

    auto* appearanceTitle =
        appearancePage->addChild<Label>("Appearance");

    appearanceTitle->setFontSize(30.);
    appearanceTitle->setWeight(600);

    auto* appearanceIntro =
        appearancePage->addChild<Label>(
            "One design language. Four expressions. "
            "Explore the pigments and optical materials "
            "that define SoftGlass.");

    appearanceIntro->setWrap(true);
    appearanceIntro->setLayoutHints({.fillWidth = true});

    auto* appearanceModeRow = row(appearancePage);

    auto* modeLabel =
        appearanceModeRow->addChild<Label>("Appearance mode");

    modeLabel->setWeight(600);

    appearanceModeRow->addStretch();

    auto* appearanceMode =
        appearanceModeRow->addChild<SegmentedControl>(
            std::vector<std::string>{"Light", "Dark"});

    appearanceMode->setLayoutHints({
        .preferredWidth = 180.
    });

    appearanceMode->setCurrentIndex(
        Theme::current().darkMode ? 1 : 0);

    std::vector<PaletteSwatch*> appearanceSwatches;

    heading(appearancePage, "Choose your appearance");

    auto* palettes = appearancePage->addChild<ContentGrid>(4, 210.);
    palettes->setLayoutHints({.fillWidth = true});

    const auto addPalette = [&](
        const char* name,
        const char* description,
        SoftGlassPalette palette)
    {
        auto* card = palettes->addChild<AppearanceCard>(
            palette, name, description);

        card->onActivated = [palette] {
            Theme::setApplicationPaletteOverride(palette);
        };
    };

    addPalette(
        "Boreal",
        "Organic tones inspired by northern forests.",
        SoftGlassPalette::Boreal);

    addPalette(
        "Arctic",
        "Cool pigments and glacial clarity.",
        SoftGlassPalette::Arctic);

    addPalette(
        "Tundra",
        "Earthy pigments and natural warmth.",
        SoftGlassPalette::Tundra);

    addPalette(
        "Aurora",
        "Luminous pigments inspired by the northern lights.",
        SoftGlassPalette::Aurora);

    heading(appearancePage, "The SoftGlass palettes");

    const auto addThemeDetails = [&](
        const char* name,
        const char* description,
        SoftGlassPalette palette)
    {
        auto* panel =
            appearancePage->addChild<FrostedSurface>(
                FrostedRole::Structural);

        panel->setLayoutHints({.fillWidth = true});
        panel->setMargins(Margins::all(20));
        panel->setSpacing(12);
        panel->setCornerRadius(16.);
        panel->setPaletteOverride(palette);

        auto* title = panel->addChild<Label>(name);
        title->setFontSize(22.);
        title->setWeight(600);

        auto* text = panel->addChild<Label>(description);
        text->setWrap(true);
        text->setLayoutHints({.fillWidth = true});

        const ColorRecipe foreground{
            [palette](const ColorProvider& provider) {
                return softGlassColors(
                    palette, provider.darkMode()).ink;
            }
        };

        title->setColor(foreground);
        text->setColor(foreground);

        const auto addSwatchGroup = [&](
            const char* groupName,
            std::initializer_list<
                std::pair<const char*, Color SoftGlassColors::*>
            > roles)
        {
            auto* groupTitle =
                panel->addChild<Label>(groupName);

            groupTitle->setWeight(600);
            groupTitle->setColor(foreground);

            auto* grid =
                panel->addChild<ContentGrid>(6, 100.);

            grid->setLayoutHints({.fillWidth = true});

            for (const auto& [name, role] : roles) {
                auto* swatch = grid->addChild<PaletteSwatch>(
                    palette, name, role);

                appearanceSwatches.push_back(swatch);
            }
        };

        addSwatchGroup("Surfaces", {
            {"Paper", &SoftGlassColors::paper},
            {"Matte", &SoftGlassColors::matte},
            {"Rail", &SoftGlassColors::rail},
            {"Surface", &SoftGlassColors::surface},
            {"Well", &SoftGlassColors::well},
            {"Border", &SoftGlassColors::border}
        });

        addSwatchGroup("Typography and interaction", {
            {"Ink", &SoftGlassColors::ink},
            {"Secondary", &SoftGlassColors::secondary},
            {"Accent", &SoftGlassColors::accent},
            {"Selected text", &SoftGlassColors::selectedText},
            {"Focus", &SoftGlassColors::focus},
            {"Success", &SoftGlassColors::success}
        });

        addSwatchGroup("Navigation", {
            {"Navigation", &SoftGlassColors::navigation},
            {"Text", &SoftGlassColors::navText},
            {"Muted text", &SoftGlassColors::navMuted},
            {"Selection", &SoftGlassColors::navSelection}
        });

        addSwatchGroup("Optical materials", {
            {"Emission", &SoftGlassColors::emission},
            {"Pigment", &SoftGlassColors::pigment},
            {"Atmosphere", &SoftGlassColors::atmosphere},
            {"Engraved", &SoftGlassColors::engraved},
            {"Rim", &SoftGlassColors::rim},
            {"Shadow", &SoftGlassColors::shadow}
        });
    };

    addThemeDetails(
        "Boreal",
        "Inspired by northern forests. Organic greens, "
        "muted stone and luminous botanical pigments "
        "create a calm, natural computing environment.",
        SoftGlassPalette::Boreal);

    addThemeDetails(
        "Arctic",
        "Inspired by glacial landscapes. Cool blue pigments, "
        "pale mineral surfaces and atmospheric illumination "
        "emphasize clarity and precision.",
        SoftGlassPalette::Arctic);

    addThemeDetails(
        "Tundra",
        "Inspired by open northern landscapes. Earthy pigments, "
        "warm stone and subdued illumination create a grounded, "
        "comfortable computing environment.",
        SoftGlassPalette::Tundra);

    addThemeDetails(
        "Aurora",
        "Inspired by the northern lights. Midnight blue resin, "
        "electric emerald illumination and atmospheric cyan "
        "evoke the luminous energy of the northern sky.",
        SoftGlassPalette::Aurora);

    appearanceMode->onCurrentChanged =
        [appearanceSwatches](int index) {
            const bool dark = index == 1;

            auto theme = Theme::baseTheme();
            const auto id = builtinThemeId(theme);

            Theme::setCurrent(
                applyBuiltinTheme(theme, id, dark));

            for (auto* swatch : appearanceSwatches)
                swatch->updateValue();
        };

    auto* footer = about->addChild<Label>(
        "Nord Software  /  Native C++20  /  Skia  /  SoftGlass");

    footer->setFontSize(11);
    footer->setWrap(true);

    auto* navigation =
        root->contentPane()->addChild<Column>();

    navigation->setLayoutHints({
        .fillWidth = true,
        .fillHeight = true
    });

    navigation->setMargins(Margins::all(24));
    navigation->setSpacing(14);

    heading(navigation, "Hierarchical navigation");

    auto* explanation =
        navigation->addChild<Label>(
            "Expand and collapse navigation groups "
            "without interrupting the active content.");

    explanation->setWrap(true);
    explanation->setLayoutHints({.fillWidth = true});

    // Credits and upstream acknowledgments.

    auto* creditsScroll =
        root->contentPane()->addChild<ScrollView>();

    creditsScroll->setLayoutHints({
        .fillWidth = true,
        .fillHeight = true
    });

    creditsScroll->setRevealFocusedChild(true);

    auto* creditsLayout =
        creditsScroll->setContent<ConstrainedColumn>(960.);

    auto* credits = creditsLayout->content();

    credits->setMargins(Margins::all(24));
    credits->setSpacing(20.);

    scrollPages.push_back(creditsScroll);
    contentPages.push_back(credits);
    routes[Credits] = creditsScroll;

    const auto creditLabel = [](
        Column* parent,
        const char* text,
        double size,
        int weight)
    {
        auto* label = parent->addChild<Label>(text);
        label->setFontSize(size);
        label->setWeight(weight);
        label->setWrap(true);
        label->setLayoutHints({.fillWidth = true});
        return label;
    };

    auto* creditsHero = credits->addChild<FrostedSurface>(
        FrostedRole::Navigation);

    creditsHero->setLayoutHints({.fillWidth = true});
    creditsHero->setMargins(Margins::all(28));
    creditsHero->setSpacing(14.);
    creditsHero->setCornerRadius(20.);
    creditsHero->setDensity(.82);

    creditLabel(
        creditsHero, "INDEPENDENT SOFTWARE DEVELOPMENT",
        11., 600)->setColor(heroForeground);

    creditLabel(
        creditsHero, "Nord Software",
        36., 600)->setColor(heroForeground);

    creditLabel(
        creditsHero, "Computing with purpose.",
        20., 600)->setColor(heroForeground);

    creditLabel(
        creditsHero,
        "Building thoughtful software, comfortable interfaces "
        "and native computing experiences.",
        14., 400)->setColor(heroForeground);

    auto* creditsArtwork =
        creditsHero->addChild<SoftGlassArtwork>();

    creditsArtwork->setLayoutHints({.fillWidth = true});

    auto* community = credits->addChild<FrostedSurface>(
        FrostedRole::Structural);

    community->setLayoutHints({.fillWidth = true});
    community->setMargins(Margins::all(22));
    community->setSpacing(12.);
    community->setCornerRadius(16.);

    creditLabel(community, "Explore our work", 24., 600);

    creditLabel(
        community,
        "Discover our repositories, follow development, "
        "report issues and contribute to Nord Software.",
        14., 400);

    creditLabel(
        community,
        "github.com/Nord-Software",
        14., 600);

    auto* github = community->addChild<Button>(
        "Visit Nord Software on GitHub");

    auto* linkStatus = community->addChild<Label>("");
    linkStatus->setWrap(true);
    linkStatus->setVisible(false);

    github->onClicked = [linkStatus] {
        constexpr auto url =
            "https://github.com/Nord-Software";

#if defined(NORD_TOOLKIT_PORTABLE_ONLY)

#if defined(_WIN32)
        const auto pid = nord::base::Process::startDetached(
            "rundll32.exe", {"url.dll,FileProtocolHandler", url});
#elif defined(__APPLE__)
        const auto pid = nord::base::Process::startDetached(
            "/usr/bin/open", {url});
#else
        const auto pid = nord::base::Process::startDetached(
            "xdg-open", {url});
#endif

        linkStatus->setText(
            pid > 0
                ? "Browser launch requested."
                : "Unable to open the browser. Visit the URL above.");

#else
        nord::base::mimeapps::openUri(url);

        linkStatus->setText(
            "Browser launch requested.");
#endif

        linkStatus->setVisible(true);
    };

    auto* acknowledgments = credits->addChild<FrostedSurface>(
        FrostedRole::Structural);

    acknowledgments->setLayoutHints({.fillWidth = true});
    acknowledgments->setMargins(Margins::all(22));
    acknowledgments->setSpacing(12.);
    acknowledgments->setCornerRadius(16.);

    creditLabel(
        acknowledgments, "Built on open-source foundations",
        24., 600);

    creditLabel(
        acknowledgments,
        "Nord Toolkit builds upon the work of independent "
        "developers and open-source communities.",
        14., 400);

    creditLabel(
        acknowledgments, "Cutefish and Reion Wong", 17., 600);

    creditLabel(
        acknowledgments,
        "Acknowledging the original toolkit foundations "
        "and their contributors.",
        14., 400);

    creditLabel(
        acknowledgments, "Skia", 17., 600);

    creditLabel(
        acknowledgments,
        "High-performance graphics and rendering.",
        14., 400);

    creditLabel(
        acknowledgments, "SDL3 and Wayland", 17., 600);

    creditLabel(
        acknowledgments,
        "Portable application hosting and native "
        "display infrastructure.",
        14., 400);

    creditLabel(
        acknowledgments,
        "Additional dependencies and their contributors "
        "are acknowledged in the repository's license "
        "and third-party attribution files.",
        14., 400);

    creditLabel(
        credits,
        "Nord Software / Nord Toolkit / SoftGlass",
        11., 600);

    collapse->onClicked = [
        split = root.get(),
        collapse, contentPages, about, navigation
    ] {
        const bool collapsed = !split->isCollapsed();

        split->setCollapsed(collapsed);

        collapse->setGlyph(
            collapsed ? "chevron-right"
                      : "chevron-left",
            16);

        collapse->setToolTip(
            collapsed ? "Show sidebar"
                      : "Hide sidebar");

        // Keep the gallery's first content clear of
        // the fixed window controls when collapsed.
        const Margins padding{
            24., collapsed ? 50. : 24., 24., 24.
        };

        for (auto* content : contentPages)
            content->setMargins(padding);
        about->setMargins(padding);
        navigation->setMargins(padding);

    };

    routes[Overview] = overviewScroll;

    const std::vector<View*> destinations = captureMode
        ? std::vector<View*>{scrollPages.front()}
        : routes;

    const auto selectPage = [
        destinations, scrollPages, overviewScroll, navigation
    ](int index) {
        for (auto* scroll : scrollPages)
            scroll->setVisible(false);

        overviewScroll->setVisible(false);
        navigation->setVisible(false);

        if (index >= 0 &&
            static_cast<std::size_t>(index) < destinations.size())
            destinations[index]->setVisible(true);
    };

    m_header->onCurrentChanged = selectPage;
    m_header->setCurrentIndex(0);
    selectPage(0);

    m_root = std::move(root);
}

double Gallery::contentHeight(double width) const
{
    const double leading =
        m_split->leadingWidthFor(width);

    const double content = std::max(
        0., width - leading);

    return std::max(
        m_header->heightForWidth(leading),
        m_page->heightForWidth(content));
}

// Renders the gallery headless, light and dark, at the scales the desktop
// offers, into PNGs to compare before and after a change.
static int capture(const std::string& directory)
{
    constexpr double width = 760;
    const Theme original = Theme::current();
    const Theme light = ColorProvider::forMode(false).theme();
    const Theme dark = ColorProvider::forMode(true).theme();

    int failures = 0;
    for (const auto& [name, theme] : {
        std::pair{"light", light},
        std::pair{"dark", dark}
    }) {
        Theme::setCurrent(theme);
        for (const double scale : {1.0, 1.25, 1.5, 2.0}) {
            Window window;
            Gallery gallery(window, true);
            window.setScale(scale);
            window.setContentView(gallery.takeRoot());
            window.overlay()->addChild<WindowPerimeter>();
            // Measured in the window, at its scale.
            window.resize({width, std::ceil(gallery.contentHeight(width))});
            window.show();
            char file[64];
            snprintf(file, sizeof(file), "/gallery-%s-%g.png", name, scale);
            if (!window.grab(kCaptureFrameNs).savePng(directory + file)) {
                fprintf(stderr, "cutefish-toolkit-gallery: cannot write %s%s\n", directory.c_str(), file);
                ++failures;
            }
        }
    }
    Theme::setCurrent(original);
    return failures ? 1 : 0;
}

int main(int argc, char** argv)
{
    std::string captureDirectory;
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument.starts_with("--capture="))
            captureDirectory = argument.substr(10);
    }
    Application application(
        argc, argv,
        captureDirectory.empty()
            ? Application::Platform::Automatic
            : Application::Platform::Headless);
    application.setApplicationId("org.nordos.toolkit-gallery");
    double quitAfter = 0;
    auto theme = loadNordAppearance();
    auto selectedTheme = builtinThemeId(theme);
    bool dark = theme.darkMode;

    for (const auto& argument : application.arguments()) {
        if (argument.starts_with("--quit-after="))
            quitAfter = std::stod(argument.substr(13));
        else if (argument == "--dark")
            dark = true;
        else if (argument == "--light")
            dark = false;
        else if (argument.starts_with("--palette=")) {
            if (const auto id =
                findBuiltinTheme(argument.substr(10)))
                selectedTheme = *id;
        }
    }

    Theme::setCurrent(
        applyBuiltinTheme(theme, selectedTheme, dark));

    if (!captureDirectory.empty())
        return capture(captureDirectory);

    Window window;
    window.setTitle("Nord Toolkit Gallery");
    window.resize({760, 720});
    window.addShortcut(ControlModifier, key::letter('q'), [&application] { application.quit(); });
    Gallery gallery(window);
    window.setContentView(gallery.takeRoot());
    window.overlay()->addChild<WindowPerimeter>();
    window.show();

    if (quitAfter > 0) {
        application.loop().startTimer(std::chrono::nanoseconds(int64_t(quitAfter * 1e9)), false,
                                      [&application] { application.quit(); });
    }
    return application.run();
}
