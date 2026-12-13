// Standalone behaviour test of src/Util/SafeFile.h (no game, no CommonLib).
// Build/run: pwsh -File tests\run-offline-test.ps1 SafeFileTest
#include "../src/Util/SafeFile.h"

#include <cstdio>
#include <stdexcept>

namespace fs = std::filesystem;
using namespace Util::SafeFile;

namespace
{
    int failures = 0;

    void Expect(const char* a_name, bool a_ok)
    {
        std::printf("%s %s\n", a_ok ? "PASS" : "FAIL", a_name);
        if (!a_ok) ++failures;
    }

    // "valid" files start with "ok:"; anything else is damaged
    std::string Parse(const fs::path& a_path)
    {
        const auto text = ReadText(a_path);
        if (text.rfind("ok:", 0) != 0) throw std::runtime_error("damaged");
        return text;
    }

    void Put(const fs::path& a_path, std::string_view a_text)
    {
        std::ofstream out{ a_path, std::ios::binary | std::ios::trunc };
        out << a_text;
    }
}

int main()
{
    const auto dir = fs::temp_directory_path() / "slpp_safefile_test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const auto file = dir / "Settings.yaml";

    // a normal write keeps the previous version as the backup
    Expect("write_first", !Write(file, "ok:1").has_value());
    Expect("write_second", !Write(file, "ok:2").has_value());
    Expect("backup_is_previous", ReadText(BackupPath(file)) == "ok:1");
    Expect("load_reads_main", Load<std::string>(file, Parse).value == std::optional<std::string>{ "ok:2" });

    // the user deletes the file to reset the settings: it must not come back from the backup
    fs::remove(file);
    Expect("deleted_file_stays_deleted", !Load<std::string>(file, Parse).value.has_value());

    // a damaged file: the backup is read and put back as the file, so the next write keeps a good backup
    Write(file, "ok:3");
    Write(file, "ok:4");  // backup = ok:3
    Put(file, "garbage");
    const auto loaded = Load<std::string>(file, Parse);
    Expect("damaged_reads_backup", loaded.value == std::optional<std::string>{ "ok:3" });
    Expect("damaged_file_restored_from_backup", ReadText(file) == "ok:3");
    Write(file, "ok:5");
    Expect("good_backup_survives_next_write", ReadText(BackupPath(file)) == "ok:3");
    // and a second start does not copy another damaged file aside
    size_t broken = 0;
    for (const auto& entry : fs::directory_iterator(dir)) broken += entry.path().filename().string().find(".broken-") != std::string::npos;
    Load<std::string>(file, Parse);
    size_t brokenAfter = 0;
    for (const auto& entry : fs::directory_iterator(dir)) brokenAfter += entry.path().filename().string().find(".broken-") != std::string::npos;
    Expect("no_new_broken_copy_on_next_start", broken == 1 && brokenAfter == 1);

    fs::remove_all(dir);
    std::printf("%s: %d failure(s)\n", failures ? "FAILED" : "OK", failures);
    return failures ? 1 : 0;
}
