#ifdef NORD_TEST_BASE_LOCALE
#include "base/locale.h"
#include "base/collator.h"
#include "base/i18n.h"
#include "base/settings.h"
#include "base/strings.h"
#include "base/json.h"
#endif

#include "base/file.h"
#include "base/file_watcher.h"
#include "base/paths.h"
#include "base/uuid.h"
#include "base/event_loop.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <set>
#include <stdexcept>
#include <thread>

using namespace nord::base;
using namespace std::chrono_literals;

namespace fs = std::filesystem;

static void check(bool passed, const char* name)
{
    if (!passed) {
        std::cerr << "FAIL: " << name << std::endl;
        throw std::runtime_error(name);
    }

    std::cout << "PASS: " << name << '\n';
}

int main()
{

    std::cout << std::unitbuf;
    std::cout << "START: Nord portability tests\n";

    const auto utf8 =
        fs::temp_directory_path().generic_u8string();

    const std::string parent(utf8.begin(), utf8.end());

    std::string directoryPath;

    {
        file::TemporaryDirectory directory(parent, "nord-test-");

        check(directory.isValid(), "Temporary directory");

        directoryPath = directory.path();

        const auto target =
            directory.path() + "/nested/document.txt";

        check(
            file::writeAtomically(target, "first"),
            "Atomic file creation");

        check(
            file::read(target) == "first",
            "File reading");

        check(
            file::writeAtomically(target, "second"),
            "Atomic file replacement");

        check(
            file::read(target) == "second",
            "Replacement contents");

        check(
            !file::read(directory.path() + "/missing"),
            "Missing file handling");

        const auto unicode =
            directory.path() + "/caf\xc3\xa9.txt";

        check(
            file::writeAtomically(unicode, "Unicode"),
            "Unicode filename creation");

        check(
            file::read(unicode) == "Unicode",
            "Unicode filename reading");

        const std::string binary("a\0b", 3);

        check(
            file::writeAtomically(target, binary),
            "Binary file writing");

        check(
            file::read(target) == binary,
            "Binary file reading");

        std::string temporaryPath;

        {
            file::TemporaryFile temporary(directory.path());

            check(temporary.isValid(), "Temporary file");

            temporaryPath = temporary.path();

            check(
                temporary.write("temporary data"),
                "Temporary file writing");
        }

        check(
            !fs::exists(fs::u8path(temporaryPath)),
            "Temporary file cleanup");
    }

    check(
        !fs::exists(fs::u8path(directoryPath)),
        "Temporary directory cleanup");

    std::set<std::string> identifiers;

    for (int i = 0; i < 1000; ++i) {
        const auto uuid = Uuid::generate();

        if (uuid.version() != 4 ||
            (uuid.bytes()[8] & 0xc0) != 0x80 ||
            Uuid::parse(uuid.toString()) != uuid)
            throw std::runtime_error("UUID validation");

        identifiers.insert(uuid.toString());
    }

    check(
        identifiers.size() == 1000,
        "UUID generation and round-trip");

    {
        EventLoop loop;

        std::thread worker([&] {
            std::this_thread::sleep_for(5ms);
            loop.post([&] { loop.quit(7); });
        });

        const int result = loop.run();
        worker.join();

        check(result == 7, "Portable event loop wakeup");
    }


    for (const auto& path : {
        paths::home(),
        paths::configHome(),
        paths::dataHome(),
        paths::cacheHome(),
        paths::stateHome(),
        paths::runtimeDirectory()
    }) {
        check(fs::u8path(path).is_absolute(),
              "Standard directory is absolute");
    }

    for (int i = 0; i < 8; ++i) {
        check(fs::u8path(paths::userDirectory(
            static_cast<paths::UserDirectory>(i)
        )).is_absolute(), "User directory discovery");
    }

#ifdef _WIN32
    check(!paths::findExecutable("cmd").empty(),
          "Windows executable discovery");
#else
    check(!paths::findExecutable("sh").empty(),
          "Linux executable discovery");
#endif

    check(paths::findExecutable(
        "nord-nonexistent-test-72f19"
    ).empty(), "Missing executable handling");


#if defined(_WIN32) || defined(__APPLE__)
    {
        EventLoop loop;
        file::TemporaryDirectory directory(parent);

        check(directory.isValid(),
              "File watcher test directory");

        const auto target =
            directory.path() + "/watched.txt";

        int changes = 0;

        auto watch = FileWatch::file(target, [&] {
            ++changes;
        }, &loop);

        check(watch.isActive(), "File watcher starts");

#ifdef __APPLE__
        constexpr auto notificationDelay = 1500ms;
#else
        constexpr auto notificationDelay = 500ms;
#endif

        const auto runFor = [&](auto duration) {
            loop.startTimer(duration, false, [&] {
                loop.quit();
            });

            loop.run();
        };

        // Positive assertions wait for the actual event.
        // Negative assertions retain a quiet observation window.
        const auto runUntil = [&](auto predicate) {
            if (predicate())
                return;

            const int poll = loop.startTimer(
                10ms, true, [&] {
                    if (predicate())
                        loop.quit();
                });

            const int timeout = loop.startTimer(
                5s, false, [&] {
                    loop.quit();
                });

            loop.run();

            loop.stopTimer(poll);
            loop.stopTimer(timeout);
        };

        check(file::writeAtomically(target, "first"),
              "Create watched file");

        runUntil([&] { return changes > 0; });

        check(changes > 0, "File creation notification");

        changes = 0;

        check(file::writeAtomically(target, "second"),
              "Replace watched file");

        runUntil([&] { return changes > 0; });

        check(changes > 0, "File replacement notification");

        changes = 0;

        check(fs::remove(fs::u8path(target)),
              "Remove watched file");

        runUntil([&] { return changes > 0; });

        check(changes > 0, "File deletion notification");

        changes = 0;

        check(file::writeAtomically(
            directory.path() + "/unrelated.txt", "other"),
            "Create unrelated file");

        runFor(notificationDelay);

        check(changes == 0, "Unrelated file ignored");

        watch.reset();

        check(!watch.isActive(), "File watcher stops");

        check(file::writeAtomically(target, "third"),
              "Create file after cancellation");

        runFor(notificationDelay);

        check(changes == 0, "No callbacks after cancellation");

        bool seen = false;

        auto folder = FileWatch::directory(
            directory.path(),
            [&](const std::string& name) {
                if (name == "new-entry.txt")
                    seen = true;
            }, &loop);

        check(folder.isActive(), "Directory watcher starts");

        check(file::writeAtomically(
            directory.path() + "/new-entry.txt", "entry"),
            "Create directory entry");

        runUntil([&] { return seen; });

        check(seen, "Directory entry notification");

        folder.reset();
    }
#endif

#ifdef NORD_TEST_BASE_LOCALE
    {
        check(strings::toDouble(" +12.5 ") == 12.5,
              "String decimal conversion");

        check(!strings::toDouble("0x1p1"),
              "String hexadecimal rejection");

        check(!strings::toDouble("+-1"),
              "String invalid sign rejection");

        check(!strings::toDouble("1e4000"),
              "String numeric overflow rejection");

        const auto parsed =
            json::Value::parse("1234.125");

        check(parsed && parsed->toDouble() == 1234.125,
              "Linked JSON numeric conversion");

        {
            file::TemporaryDirectory directory(parent);

            check(directory.isValid(),
                  "Settings test directory");

            const auto path =
                directory.path() + "/numbers.ini";

            {
                Settings settings(path);

                settings.setValue("decimal", 12.5);
                settings.setValue("invalid", "1.2junk");
                settings.setValue("plus", "+1");

                check(settings.doubleValue("decimal") == 12.5,
                      "Settings decimal conversion");

                check(settings.doubleValue("invalid", -1) == -1,
                      "Settings invalid number fallback");

                check(settings.doubleValue("plus", -1) == -1,
                      "Settings invalid sign fallback");

                check(settings.sync(),
                      "Numeric settings saved");
            }

            Settings reopened(path);

            check(reopened.doubleValue("decimal") == 12.5,
                  "Numeric settings persistence");
        }

        Locale english("en_US");

        check(english.language() == "en",
              "Explicit locale language");

        check(english.territory() == "US",
              "Explicit locale territory");

        check(english.toString(1234.5, 2) == "1,234.50",
              "English number formatting");

        Locale german("de_DE");

        check(german.decimalPoint() == ",",
              "German decimal separator");

        check(!Locale::system().name().empty(),
              "System locale discovery");

        check(!Locale::systemLanguage().empty(),
              "System language discovery");

        Collator collator(english);
        collator.setNumericMode(true);

        check(collator.compare("File 2", "File 10") < 0,
              "Numeric collation");

        const auto local =
            DateTime::fromSecondsSinceEpoch(1704067200);

        check(local.date.isValid() && local.time.isValid(),
              "Local date and time conversion");

        using namespace std::chrono;

        const auto day = sys_days{
            year{local.date.year} /
            month{unsigned(local.date.month)} /
            std::chrono::day{unsigned(local.date.day)}
        };

        const auto reconstructed =
            day + hours(local.time.hour)
                + minutes(local.time.minute)
                + seconds(local.time.second)
                - seconds(local.utcOffset);

        check(duration_cast<seconds>(
                  reconstructed.time_since_epoch()).count()
                  == 1704067200,
              "Timezone offset round-trip");

        check(!local.zoneId.empty(),
              "System timezone discovery");
    }
#endif

#if defined(__APPLE__) && defined(NORD_TEST_BASE_LOCALE)
    {
        check(!Locale::systemRegion().empty(),
              "macOS system region discovery");

        const char* previous = std::getenv("LC_ALL");
        const bool hadPrevious = previous != nullptr;
        const std::string saved = previous ? previous : "";

        check(setenv("LC_ALL", "de_DE.UTF-8", 1) == 0,
              "Explicit locale override");

        Locale::reloadSystem();

        check(Locale::system().language() == "de",
              "macOS locale override language");

        check(Locale::system().decimalPoint() == ",",
              "macOS locale override formatting");

        if (hadPrevious)
            setenv("LC_ALL", saved.c_str(), 1);
        else
            unsetenv("LC_ALL");

        Locale::reloadSystem();

        check(
            nord::i18n::format(
                "Hello {name}", {{"name", "Nord"}})
                == "Hello Nord",
            "Named translation placeholders");
    }
#endif

#if defined(_WIN32) && defined(NORD_TEST_BASE_LOCALE)
    {
        Locale::setProcessLocale();

        nord::i18n::setDomain("nord-portability-test");

        check(
            std::string(nord::i18n::tr("Hello")) == "Hallo",
            "Translated catalog lookup");

        check(
            std::string(nord::i18n::trc("menu", "Open"))
                == "\xc3\x96" "ffnen",
            "Context-aware UTF-8 translation");

        check(
            nord::i18n::trn("{n} file", "{n} files", 1)
                == "1 Datei",
            "Singular translation");

        check(
            nord::i18n::trn("{n} file", "{n} files", 2)
                == "2 Dateien",
            "Plural translation");

        check(
            std::string(nord::i18n::tr("Untranslated"))
                == "Untranslated",
            "Missing translation fallback");

        check(
            nord::i18n::format(
                "Hello {name}", {{"name", "Nord"}})
                == "Hello Nord",
            "Named translation placeholders");
    }
#endif

    std::cout << "ALL PORTABILITY TESTS PASSED\n";
}
