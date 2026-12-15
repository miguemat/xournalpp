#include "HandwritingRecognizer.h"

#include <glib.h>  // for g_shell_parse_argv

#include "util/StringUtils.h"  // for char_cast
#include "util/i18n.h"         // for _

#include "ExternalCommandRecognizer.h"
#include "OcrLiveSettings.h"

namespace xoj::ocr {

auto createRecognizer(const OcrLiveSettings& settings, const fs::path& resourceDir, std::string& error)
        -> std::unique_ptr<HandwritingRecognizer> {
    if (settings.engine == "windows") {
#ifdef _WIN32
        const fs::path script = resourceDir / "windows-ink-recognizer.ps1";
        if (!fs::exists(script)) {
            error = std::string(_("The Windows recognition helper is missing: ")) + std::string(char_cast(script.u8string()));
            return nullptr;
        }
        std::vector<std::string> argv = {"powershell.exe",
                                         "-NoProfile",
                                         "-NonInteractive",
                                         "-ExecutionPolicy",
                                         "Bypass",
                                         "-File",
                                         std::string(char_cast(script.u8string())),
                                         "-Language",
                                         settings.language};
        return std::make_unique<ExternalCommandRecognizer>(std::move(argv), true, _("Windows handwriting recognition"));
#else
        error = _("The Windows handwriting recognition is only available on Windows. Choose an external program.");
        return nullptr;
#endif
    }

    if (settings.engine == "command") {
        if (settings.command.empty()) {
            error = _("No recognition program is configured (OCR Live settings).");
            return nullptr;
        }
        gint argc = 0;
        gchar** argvRaw = nullptr;
        GError* err = nullptr;
        if (!g_shell_parse_argv(settings.command.c_str(), &argc, &argvRaw, &err)) {
            error = std::string(_("Invalid recognition command: ")) + (err ? err->message : "");
            if (err) {
                g_error_free(err);
            }
            return nullptr;
        }
        std::vector<std::string> argv(argvRaw, argvRaw + argc);
        g_strfreev(argvRaw);
        return std::make_unique<ExternalCommandRecognizer>(std::move(argv), settings.commandPersistent,
                                                           _("External program"));
    }

    error = std::string(_("Unknown recognition engine: ")) + settings.engine;
    return nullptr;
}

}  // namespace xoj::ocr
