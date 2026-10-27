/*
 * Xournal++
 *
 * This file is part of the Xournal UnitTests
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#include <optional>
#include <vector>

#include "gui/toolbarMenubar/ColorToolItem.h"
#include "gui/toolbarMenubar/ComboToolButton.h"
#include "gui/toolbarMenubar/SeparatorItem.h"
#include "gui/toolbarMenubar/SpacerItem.h"
#include "gui/toolbarMenubar/StylePopoverFactory.h"
#include "gui/toolbarMenubar/ToolButton.h"
#include "util/GVariantTemplate.h"
#include "util/NamedColor.h"
#include "util/raii/GObjectSPtr.h"

#include "../dialog/GtkTest.h"

class ToolbarItemsGtkTest: public GtkTest {
    void runTest(GtkApplication* app) override {
        GtkWidget* window = gtk_application_window_new(app);
        ASSERT_NE(window, nullptr);

        // 1. Test StylePopoverFactory
        std::vector<StylePopoverFactory::Entry> styleEntries = {
                StylePopoverFactory::Entry("Thin", "line-style-plain", 1),
                StylePopoverFactory::Entry("Thick", "line-style-dash", 2)};
        StylePopoverFactory popoverFactory(Action::TOOL_PEN_SIZE, std::move(styleEntries));
        xoj::util::WidgetSPtr popover(popoverFactory.createPopover(), xoj::util::adopt);
        ASSERT_NE(popover.get(), nullptr);
        EXPECT_TRUE(GTK_IS_POPOVER(popover.get()));

        // 2. Test ToolButton (plain, toggle, and with PopoverFactory)
        ToolButton plainBtn("SAVE", AbstractToolItem::Category::FILES, Action::SAVE, "document-save", "Save", false);
        EXPECT_EQ(plainBtn.getId(), "SAVE");
        EXPECT_EQ(plainBtn.getToolDisplayName(), "Save");
        auto plainItem = plainBtn.createToolItem(true);
        ASSERT_NE(plainItem.get(), nullptr);
        EXPECT_TRUE(GTK_IS_WIDGET(plainItem.get()));

        ToolButton toggleBtn("PEN", AbstractToolItem::Category::TOOLS, Action::TOOL_PEN_SIZE,
                             makeGVariant(1), "tool-pencil", "Pen");
        toggleBtn.setPopoverFactory(&popoverFactory);
        auto toggleItemH = toggleBtn.createToolItem(true);
        auto toggleItemV = toggleBtn.createToolItem(false);
        ASSERT_NE(toggleItemH.get(), nullptr);
        ASSERT_NE(toggleItemV.get(), nullptr);

        // 3. Test SeparatorItem and SpacerItem
        SeparatorItem sep("SEPARATOR");
        auto sepH = sep.createToolItem(true);
        auto sepV = sep.createToolItem(false);
        ASSERT_NE(sepH.get(), nullptr);
        ASSERT_NE(sepV.get(), nullptr);

        SpacerItem spacer("SPACER");
        auto spacerH = spacer.createToolItem(true);
        auto spacerV = spacer.createToolItem(false);
        ASSERT_NE(spacerH.get(), nullptr);
        ASSERT_NE(spacerV.get(), nullptr);

        // 4. Test ColorToolItem
        Palette palette(fs::path{});
        palette.load_default();
        const NamedColor& namedColor = palette.getColorAt(0);
        ColorToolItem colorItem(namedColor, std::nullopt);
        EXPECT_EQ(colorItem.getColor(), namedColor.getColor());
        auto colorWidget = colorItem.createToolItem(true);
        ASSERT_NE(colorWidget.get(), nullptr);

        // 5. Test ComboToolButton
        ActionRef comboAction(
                g_simple_action_new_stateful("test-combo", G_VARIANT_TYPE_INT32, g_variant_new_int32(1)),
                xoj::util::adopt);
        std::vector<ComboToolButton::Entry> comboEntries = {
                ComboToolButton::Entry("Option 1", "document-new", 1),
                ComboToolButton::Entry("Option 2", "document-open", 2)};
        ComboToolButton comboBtn("COMBO", AbstractToolItem::Category::TOOLS, "document-new", "Combo Tool",
                                 std::move(comboEntries), comboAction);
        auto comboWidgetH = comboBtn.createToolItem(true);
        auto comboWidgetV = comboBtn.createToolItem(false);
        ASSERT_NE(comboWidgetH.get(), nullptr);
        ASSERT_NE(comboWidgetV.get(), nullptr);
    }
};

TEST_F(ToolbarItemsGtkTest, createToolbarItemsAndPopovers) {}
