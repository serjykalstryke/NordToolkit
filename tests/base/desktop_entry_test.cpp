// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <memory>

#include "base/application_registry.h"
#include "base/desktop_entry.h"
#include "base/event_loop.h"
#include "base/file.h"
#include "base/paths.h"

using namespace nord::base;
using namespace std::chrono_literals;

static constexpr const char* kEntry = R"(# A comment
[Desktop Entry]
Type=Application
Name=Text Editor
Name[de]=Texteditor
Name[sr@latin]=Uređivač
Comment=Edit text\sfiles
Icon=accessories-text-editor
Exec=editor --new-window %F --icon=%i --name "%c" 'quoted arg'
Categories=Utility;TextEditor;
Keywords=text;editor;
NotShowIn=Other;
Actions=new;

[Desktop Action new]
Name=New Window
Exec=editor --new
)";

TEST(DesktopEntryTest, ParsesLocalizedEntries)
{
    const auto entry = DesktopEntry::parse("org.example.editor", "/x/org.example.editor.desktop", kEntry, "de_DE");
    ASSERT_TRUE(entry);
    EXPECT_EQ(entry->name, "Texteditor");
    EXPECT_EQ(entry->comment, "Edit text files");
    EXPECT_EQ(entry->categories, (std::vector<std::string>{"Utility", "TextEditor"}));
    ASSERT_EQ(entry->actions.size(), 1u);
    EXPECT_EQ(entry->actions[0].name, "New Window");
    EXPECT_EQ(DesktopEntry::parse("a", "a", kEntry, "sr_RS@latin")->name, "Uređivač");
    EXPECT_EQ(DesktopEntry::parse("a", "a", kEntry, "en_US")->name, "Text Editor");
    EXPECT_TRUE(entry->shouldShow());
    EXPECT_FALSE(entry->shouldShow({"Other"}));
    EXPECT_TRUE(entry->startupNotify);
    const char* quiet = "[Desktop Entry]\nType=Application\nName=x\nStartupNotify=false\n";
    EXPECT_FALSE(DesktopEntry::parse("a", "a", quiet, "en_US")->startupNotify);

    EXPECT_FALSE(DesktopEntry::parse("a", "a", "[Desktop Entry]\nType=Link\nName=x\n", "en_US"));
    EXPECT_TRUE(DesktopEntry::parse("a", "a", "[Desktop Entry]\nType=Application\nHidden=true\n", "en_US"));
}

TEST(DesktopEntryTest, ExpandsFieldCodes)
{
    const auto entry = DesktopEntry::parse("e", "/x/e.desktop", kEntry, "en_US");
    ASSERT_TRUE(entry);
    EXPECT_EQ(entry->command(), (std::vector<std::string>{"editor", "--new-window", "--icon=", "--name",
                                                          "Text Editor", "quoted arg"}));
    EXPECT_EQ(entry->commandForArguments({"/a", "/b"}),
              (std::vector<std::string>{"editor", "--new-window", "/a", "/b", "--icon=", "--name", "Text Editor",
                                        "quoted arg"}));
    EXPECT_EQ(DesktopEntry::parseExec("app %u %i"), std::vector<std::string>{"app"});
}

TEST(ApplicationRegistryTest, ScansAndResolves)
{
    file::TemporaryDirectory directory(
        std::filesystem::temp_directory_path().string(),
        "nord-registry-test-");

    ASSERT_TRUE(directory.isValid());

    const std::string path =
        directory.path() + "/org.example.Settings.desktop";

    ASSERT_TRUE(file::writeAtomically(
        path,
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=Settings\n"
        "Exec=/usr/bin/example-settings\n"
        "StartupWMClass=org.example.Settings\n"));

    EventLoop loop;
    auto registry = ApplicationRegistry::create(
        loop, {directory.path()});

    EXPECT_TRUE(registry->isLoading());

    Subscription subscription =
        registry->changed.connect([&loop] { loop.quit(); });

    const int timer =
        loop.startTimer(5s, false, [&loop] { loop.quit(); });

    loop.run();
    loop.stopTimer(timer);

    ASSERT_FALSE(registry->isLoading());
    ASSERT_EQ(registry->entries().size(), 1u);

    const auto& entry = registry->entries().front();

    EXPECT_EQ(registry->byId("org.example.Settings"), entry);
    EXPECT_EQ(registry->byPath(path), entry);

    EXPECT_EQ(registry->resolveWindow(
        "", "", "/usr/bin/example-settings",
        "example-settings"), entry);

    EXPECT_EQ(registry->resolveWindow(
        "org.example.Settings", "", "", ""), entry);
}

// Runs the loop until the registry has read its directories again.
static bool waitForScan(EventLoop& loop, ApplicationRegistry& registry, std::chrono::milliseconds timeout)
{
    bool scanned = false;
    Subscription subscription = registry.changed.connect([&] {
        scanned = true;
        loop.quit();
    });
    const int timer = loop.startTimer(timeout, false, [&loop] { loop.quit(); });
    loop.run();
    loop.stopTimer(timer);
    return scanned;
}

static std::string launcherEntry(const std::string& name, const std::string& windowClass)
{
    return "[Desktop Entry]\nType=Application\nName=" + name + "\nExec=launcher \"/opt/" + name + "/" + name
        + "\" %U\nStartupWMClass=" + windowClass + "\nNoDisplay=true\n";
}

TEST(ApplicationRegistryTest, IncludesSnapExportsAfterNativeAndFlatpakEntries)
{
    EXPECT_EQ(ApplicationRegistry::desktopPaths(),
              (std::vector<std::string>{paths::dataHome() + "/applications",
                                        paths::dataHome() + "/flatpak/exports/share/applications",
                                        "/var/lib/flatpak/exports/share/applications",
                                        "/usr/local/share/applications", "/usr/share/applications",
                                        "/var/lib/snapd/desktop/applications"}));
}

TEST(ApplicationRegistryTest, TracksSnapExportInstallRefreshAndRemoval)
{
    file::TemporaryDirectory directory(std::filesystem::temp_directory_path().string(), "cutefish-snap-test-");
    ASSERT_TRUE(directory.isValid());
    const std::string applications = directory.path() + "/desktop/applications";
    const std::string path = applications + "/example_example.desktop";

    EventLoop loop;
    auto registry = ApplicationRegistry::create(loop, {applications});
    ASSERT_TRUE(waitForScan(loop, *registry, 5s));
    EXPECT_TRUE(registry->applications().empty());

    const std::string contents =
        "[Desktop Entry]\nType=Application\nName=Example\n"
        "Exec=env BAMF_DESKTOP_FILE_HINT=" + path + " /snap/bin/example %U\n"
        "Icon=/snap/example/current/meta/gui/icon.png\nStartupWMClass=example\n"
        "X-SnapInstanceName=example\nX-SnapAppName=example\n";
    ASSERT_TRUE(file::writeAtomically(path, contents));
    ASSERT_TRUE(waitForScan(loop, *registry, 5s));
    const auto entry = registry->byId("example_example");
    ASSERT_NE(entry, nullptr);
    ASSERT_EQ(registry->applications().size(), 1u);
    EXPECT_EQ(entry->icon, "/snap/example/current/meta/gui/icon.png");
    EXPECT_EQ(entry->commandForArguments({"https://example.org/"}),
              (std::vector<std::string>{"env", "BAMF_DESKTOP_FILE_HINT=" + path, "/snap/bin/example",
                                        "https://example.org/"}));
    EXPECT_EQ(registry->resolveWindow("", "example", "", ""), entry);

    ASSERT_TRUE(file::writeAtomically(path, contents + "NoDisplay=true\n"));
    ASSERT_TRUE(waitForScan(loop, *registry, 5s));
    EXPECT_TRUE(registry->applications().empty());

    ASSERT_TRUE(std::filesystem::remove(path));
    ASSERT_TRUE(waitForScan(loop, *registry, 5s));
    EXPECT_EQ(registry->byId("example_example"), nullptr);
}

TEST(ApplicationRegistryTest, NamesAWindowOfASharedLauncherByItsAppId)
{
    file::TemporaryDirectory directory(std::filesystem::temp_directory_path().string(), "cutefish-test-");
    ASSERT_TRUE(directory.isValid());
    ASSERT_TRUE(file::writeAtomically(directory.path() + "/org.example.Clip.desktop",
                                      launcherEntry("Clip", "org.example.Clip")));
    ASSERT_TRUE(file::writeAtomically(directory.path() + "/org.example.Edit.desktop",
                                      launcherEntry("Edit", "org.example.Edit")));

    EventLoop loop;
    std::unique_ptr<ApplicationRegistry> registry = ApplicationRegistry::create(loop, {directory.path()});
    ASSERT_TRUE(waitForScan(loop, *registry, 5s));
    ASSERT_EQ(registry->entries().size(), 2u);

    const std::string launcher = "/usr/bin/launcher";
    EXPECT_EQ(registry->resolveWindow("org.example.Edit", "org.example.Edit", launcher, "launcher"),
              registry->byId("org.example.Edit"));
    EXPECT_EQ(registry->resolveWindow("org.example.Clip", "org.example.Clip", launcher, "launcher"),
              registry->byId("org.example.Clip"));
}

TEST(ApplicationRegistryTest, NamesAWindowByTheOnlyEntryForItsProgram)
{
    file::TemporaryDirectory directory(std::filesystem::temp_directory_path().string(), "cutefish-test-");
    ASSERT_TRUE(directory.isValid());
    ASSERT_TRUE(file::writeAtomically(directory.path() + "/org.example.Edit.desktop",
                                      launcherEntry("Edit", "org.example.Edit")));

    EventLoop loop;
    std::unique_ptr<ApplicationRegistry> registry = ApplicationRegistry::create(loop, {directory.path()});
    ASSERT_TRUE(waitForScan(loop, *registry, 5s));
    EXPECT_EQ(registry->resolveWindow("", "", "/usr/bin/launcher", "launcher"), registry->byId("org.example.Edit"));
}

TEST(ApplicationRegistryTest, WatchesADirectoryOnceItCanBeWatched)
{
    file::TemporaryDirectory directory(std::filesystem::temp_directory_path().string(), "cutefish-test-");
    ASSERT_TRUE(directory.isValid());
    namespace fs = std::filesystem;
    // Without read access inotify refuses the watch, as it does when the
    // user's watches have run out.
    fs::permissions(directory.path(), fs::perms::none);

    EventLoop loop;
    std::unique_ptr<ApplicationRegistry> registry = ApplicationRegistry::create(loop, {directory.path()});
    ASSERT_TRUE(waitForScan(loop, *registry, 5s));
    EXPECT_TRUE(registry->entries().empty());

    fs::permissions(directory.path(), fs::perms::owner_all);
    ASSERT_TRUE(file::writeAtomically(directory.path() + "/org.example.Edit.desktop",
                                      launcherEntry("Edit", "org.example.Edit")));
    ASSERT_TRUE(waitForScan(loop, *registry, 10s));
    EXPECT_NE(registry->byId("org.example.Edit"), nullptr);
}

TEST(DesktopEntryTest, KeepsEmptyQuotedArguments)
{
    EXPECT_EQ(DesktopEntry::parseExec(R"(app --title "" '' --next %f)"),
              (std::vector<std::string>{"app", "--title", "", "", "--next"}));
}

TEST(ApplicationRegistryTest, NordPointersDetermineMenuVisibility)
{
    file::TemporaryDirectory directory(
        std::filesystem::temp_directory_path().string(),
        "nord-pointer-test-");

    ASSERT_TRUE(directory.isValid());

    const std::string desktop =
        directory.path() + "/desktop";

    const std::string applications =
        directory.path() + "/Applications";

    const std::string pointer =
        applications + "/ChatGPT.nord";

    const std::string api =
        directory.path() + "/user-api";

    std::filesystem::create_directories(desktop);
    std::filesystem::create_directories(applications);

    ASSERT_TRUE(file::writeAtomically(
        desktop + "/nord-preview-chatgpt.desktop",
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=ChatGPT\n"
        "Icon=chatgpt\n"
        "Exec=old-preview-launch chatgpt\n"));

    ASSERT_TRUE(file::writeAtomically(
        desktop + "/unregistered.desktop",
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=Unregistered Application\n"
        "Exec=unregistered\n"));

    ASSERT_TRUE(file::writeAtomically(
        pointer,
        R"({"format":1,"application":"chatgpt"})"));

    const std::string script =
        "#!/usr/bin/python3\n"
        "import json\n"
        "from pathlib import Path\n"
        "p = Path(__file__).parent / "
        "'Applications/ChatGPT.nord'\n"
        "apps = []\n"
        "if p.is_file():\n"
        "    apps.append({"
        "'id':'chatgpt', 'desktop_id': 'nord-preview-chatgpt', 'icon': 'nord-catalog-test-icon',"
        "'name':'ChatGPT',"
        "'category':'Applications',"
        "'reference':str(p)})\n"
        "print(json.dumps({"
        "'version':1,'ok':True,'result':apps}))\n";

    ASSERT_TRUE(file::writeAtomically(api, script));

    std::filesystem::permissions(
        api,
        std::filesystem::perms::owner_all,
        std::filesystem::perm_options::replace);

    EventLoop loop;

    auto registry = ApplicationRegistry::create(
        loop, {desktop}, {applications}, api);

    ASSERT_TRUE(waitForScan(loop, *registry, 15s));

    ASSERT_EQ(registry->applications().size(), 1u);

    const auto entry = registry->applications().front();

    EXPECT_EQ(entry->name, "ChatGPT");
    EXPECT_EQ(entry->path, pointer);
    EXPECT_EQ(entry->icon, "nord-catalog-test-icon");

    EXPECT_EQ(
        entry->command(),
        (std::vector<std::string>{
            "/usr/local/bin/nord-user-api",
            "launch",
            "chatgpt"
        }));

    // Compatibility metadata remains available.
    EXPECT_NE(registry->byId("unregistered"), nullptr);

    // Removing the User Space pointer removes the app
    // from the Grid without uninstalling its payload.
    ASSERT_TRUE(std::filesystem::remove(pointer));

    ASSERT_TRUE(waitForScan(loop, *registry, 15s));
    EXPECT_TRUE(registry->applications().empty());
}
