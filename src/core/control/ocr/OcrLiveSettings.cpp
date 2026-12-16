#include "OcrLiveSettings.h"

#include <algorithm>  // for clamp

#include <glib.h>  // for GKeyFile

#include "util/PathUtil.h"     // for getConfigFile
#include "util/StringUtils.h"  // for char_cast

namespace xoj::ocr {

namespace {
constexpr auto GROUP = "OcrLive";

auto readString(GKeyFile* kf, const char* key, const std::string& def) -> std::string {
    gchar* value = g_key_file_get_string(kf, GROUP, key, nullptr);
    if (!value) {
        return def;
    }
    std::string result(value);
    g_free(value);
    return result;
}

auto readDouble(GKeyFile* kf, const char* key, double def) -> double {
    GError* err = nullptr;
    double value = g_key_file_get_double(kf, GROUP, key, &err);
    if (err) {
        g_error_free(err);
        return def;
    }
    return value;
}

auto readBool(GKeyFile* kf, const char* key, bool def) -> bool {
    GError* err = nullptr;
    gboolean value = g_key_file_get_boolean(kf, GROUP, key, &err);
    if (err) {
        g_error_free(err);
        return def;
    }
    return value;
}
}  // namespace

auto OcrLiveSettings::defaultEngine() -> std::string {
#ifdef _WIN32
    return "windows";
#else
    return "command";
#endif
}

auto OcrLiveSettings::defaultFile() -> fs::path { return Util::getConfigFile("ocrlive.ini"); }

void OcrLiveSettings::load(const fs::path& file) {
    engine = defaultEngine();

    GKeyFile* kf = g_key_file_new();
    if (!g_key_file_load_from_file(kf, char_cast(file.u8string().c_str()), G_KEY_FILE_NONE, nullptr)) {
        g_key_file_free(kf);
        return;  // keep the defaults
    }

    engine = readString(kf, "engine", engine);
    command = readString(kf, "command", command);
    commandPersistent = readBool(kf, "commandPersistent", commandPersistent);
    language = readString(kf, "language", language);
    mode = readString(kf, "mode", mode);
    if (mode != "pause" && mode != "line" && mode != "manual") {
        mode = "pause";
    }
    fontName = readString(kf, "fontName", fontName);
    fontSize = std::clamp(readDouble(kf, "fontSize", fontSize), 0.0, 400.0);
    usePenColor = readBool(kf, "usePenColor", usePenColor);
    fixedColor = static_cast<uint32_t>(std::clamp(readDouble(kf, "fixedColor", fixedColor), 0.0, 16777215.0));
    delayMs = static_cast<unsigned int>(std::clamp(readDouble(kf, "delayMs", delayMs), 100.0, 10000.0));
    maxLineHeight = std::clamp(readDouble(kf, "maxLineHeight", maxLineHeight), 10.0, 1000.0);

    g_key_file_free(kf);
}

void OcrLiveSettings::save(const fs::path& file) const {
    GKeyFile* kf = g_key_file_new();
    g_key_file_set_string(kf, GROUP, "engine", engine.c_str());
    g_key_file_set_string(kf, GROUP, "command", command.c_str());
    g_key_file_set_boolean(kf, GROUP, "commandPersistent", commandPersistent);
    g_key_file_set_string(kf, GROUP, "language", language.c_str());
    g_key_file_set_string(kf, GROUP, "mode", mode.c_str());
    g_key_file_set_string(kf, GROUP, "fontName", fontName.c_str());
    g_key_file_set_double(kf, GROUP, "fontSize", fontSize);
    g_key_file_set_boolean(kf, GROUP, "usePenColor", usePenColor);
    g_key_file_set_double(kf, GROUP, "fixedColor", fixedColor);
    g_key_file_set_double(kf, GROUP, "delayMs", delayMs);
    g_key_file_set_double(kf, GROUP, "maxLineHeight", maxLineHeight);

    GError* err = nullptr;
    if (!g_key_file_save_to_file(kf, char_cast(file.u8string().c_str()), &err)) {
        g_warning("OCR Live: could not save the settings: %s", err ? err->message : "unknown error");
        if (err) {
            g_error_free(err);
        }
    }
    g_key_file_free(kf);
}

}  // namespace xoj::ocr
