// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include <gtest/gtest.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

// The messages of an interface in the protocol file, in order: their order
// is their opcode, which the compositor's copy must share.
static std::vector<std::string> messages(const std::string& xml, const std::string& interface,
                                         const std::string& kind)
{
    std::vector<std::string> names;
    const size_t start = xml.find("<interface name=\"" + interface + "\"");
    if (start == std::string::npos)
        return names;
    const size_t end = xml.find("</interface>", start);
    const std::string tag = "<" + kind + " name=\"";
    for (size_t at = xml.find(tag, start); at < end; at = xml.find(tag, at + 1)) {
        const size_t from = at + tag.size();
        names.push_back(xml.substr(from, xml.find('"', from) - from));
    }
    return names;
}

// The desktop's trimmed cutefish_shell_v1: the requests the toolkit sends
// keep these opcodes.
TEST(ShellProtocolTest, DesktopInterfaceIsTheTrimmedOne)
{
    std::ifstream file(CUTEFISH_TOOLKIT_PROTOCOL_DIR "/cutefish-shell-v1.xml");
    ASSERT_TRUE(file.good());
    std::stringstream stream;
    stream << file.rdbuf();
    const std::string xml = stream.str();

    EXPECT_EQ(messages(xml, "cutefish_shell_v1", "request"),
              (std::vector<std::string>{"destroy", "get_shell_surface", "get_dock_application", "get_dock_tasks"}));
    EXPECT_EQ(messages(xml, "cutefish_shell_surface_v1", "request"),
              (std::vector<std::string>{"destroy", "set_role", "set_focus_policy", "activate", "set_output", "set_dock_layout"}));
    EXPECT_EQ(messages(xml, "cutefish_shell_surface_v1", "event"), (std::vector<std::string>{"work_area"}));
    EXPECT_EQ(messages(xml, "cutefish_dock_application_v1", "request"),
              (std::vector<std::string>{"destroy", "activate", "minimize"}));
    EXPECT_EQ(messages(xml, "cutefish_dock_tasks_v1", "request"),
              (std::vector<std::string>{"destroy", "activate", "minimize", "set_target"}));
    EXPECT_EQ(
        messages(xml, "cutefish_dock_application_v1", "event"),
        (std::vector<std::string>{"changed"}));

    EXPECT_EQ(
        messages(xml, "cutefish_dock_tasks_v1", "event"),
        (std::vector<std::string>{"changed", "changed_identified"}));
}


TEST(ShellProtocolTest, FloatingPanelPreservesRoleCompatibility)
{
    std::ifstream file(CUTEFISH_TOOLKIT_PROTOCOL_DIR "/cutefish-shell-v1.xml");
    ASSERT_TRUE(file.good());

    std::stringstream stream;
    stream << file.rdbuf();
    const std::string xml = stream.str();

    EXPECT_NE(xml.find(
        "<interface name=\"cutefish_shell_v1\" version=\"7\">"),
        std::string::npos);

    EXPECT_NE(xml.find(
        "<interface name=\"cutefish_shell_surface_v1\" version=\"7\">"),
        std::string::npos);

    EXPECT_NE(xml.find("<entry name=\"desktop\" value=\"0\""),
        std::string::npos);

    EXPECT_NE(xml.find("<entry name=\"dock\" value=\"1\" since=\"2\""),
        std::string::npos);

    EXPECT_NE(xml.find("<entry name=\"floating_panel\" value=\"2\" since=\"7\""),
        std::string::npos);
}
