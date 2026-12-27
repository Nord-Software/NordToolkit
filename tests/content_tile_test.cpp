// SPDX-License-Identifier: BSD-3-Clause

#include <gtest/gtest.h>
#include <memory>
#include <optional>

#include "test_views.h"
#include "ui/content_tile.h"
#include "ui/window.h"

using namespace nord::ui;
using test::Box;

TEST(ContentTileTest, PreviewMaximumSize)
{
    Window window;

    auto artwork = std::make_unique<Box>(SizeF{48, 48});
    auto* preview = artwork.get();

    auto content = std::make_unique<ContentTile>(
        std::move(artwork), "Application", "Source", 1.6);

    auto* tile = content.get();

    window.resize({320, 280});
    window.setContentView(std::move(content));
    window.show();
    window.grab();

    const auto original = preview->geometry();
    const auto tileGeometry = tile->geometry();
    const auto preferredSize = tile->sizeHint();

    ASSERT_GT(original.width, 72);
    ASSERT_GT(original.height, 72);

    tile->setPreviewMaximumSize(SizeF{72, 72});
    window.grab();

    const auto limited = preview->geometry();

    EXPECT_DOUBLE_EQ(limited.width, 72);
    EXPECT_DOUBLE_EQ(limited.height, 72);

    EXPECT_NEAR(
        limited.x + limited.width / 2,
        original.x + original.width / 2, 0.01);

    EXPECT_NEAR(
        limited.y + limited.height / 2,
        original.y + original.height / 2, 0.01);

    EXPECT_EQ(tile->geometry(), tileGeometry);
    EXPECT_EQ(tile->sizeHint(), preferredSize);

    // A maximum larger than the available surface must not
    // enlarge the preview beyond its original bounds.
    tile->setPreviewMaximumSize(SizeF{10000, 10000});
    window.grab();

    EXPECT_EQ(preview->geometry(), original);

    // Removing the maximum restores the original behavior.
    tile->setPreviewMaximumSize(SizeF{72, 72});
    window.grab();

    tile->setPreviewMaximumSize(std::nullopt);
    window.grab();

    EXPECT_EQ(preview->geometry(), original);
}
