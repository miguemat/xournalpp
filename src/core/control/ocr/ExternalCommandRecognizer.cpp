#include "ExternalCommandRecognizer.h"

#include <deque>    // for deque
#include <locale>   // for locale::classic
#include <memory>   // for unique_ptr, make_shared
#include <sstream>  // for ostringstream
#include <utility>  // for move

#include <gio/gio.h>
#include <glib.h>

#include "util/Assert.h"  // for xoj_assert
#include "util/i18n.h"    // for _

namespace xoj::ocr {

namespace {
auto trim(const std::string& s) -> std::string {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

struct Request {
    std::string input;
    RecognitionCallback cb;
};
}  // namespace

/**
 * Everything the asynchronous operations need. It is shared with the pending GIO callbacks, so that it outlives the
 * recognizer if a callback is still queued when the recognizer is destroyed.
 */
struct ExternalCommandRecognizer::State {
    std::vector<std::string> argv;
    bool persistent = false;
    bool destroyed = false;
    GCancellable* cancellable = g_cancellable_new();

    // Persistent mode
    GSubprocess* proc = nullptr;
    GDataInputStream* reader = nullptr;
    std::deque<Request> queue;
    bool busy = false;

    ~State() {
        resetProcess();
        g_object_unref(cancellable);
    }

    void resetProcess() {
        if (reader) {
            g_object_unref(reader);
            reader = nullptr;
        }
        if (proc) {
            g_subprocess_force_exit(proc);
            g_object_unref(proc);
            proc = nullptr;
        }
    }

    auto spawn(GSubprocessFlags flags, std::string& error) -> GSubprocess* {
        std::vector<const gchar*> cargv;
        cargv.reserve(argv.size() + 1);
        for (const auto& a: argv) {
            cargv.push_back(a.c_str());
        }
        cargv.push_back(nullptr);

        GError* err = nullptr;
        GSubprocess* p = g_subprocess_newv(cargv.data(), flags, &err);
        if (!p) {
            error = err ? err->message : "could not start the recognizer";
            if (err) {
                g_error_free(err);
            }
        }
        return p;
    }

    /// Report an error for every queued request (persistent mode)
    void failAll(const std::string& message) {
        resetProcess();
        busy = false;
        auto pending = std::move(queue);
        queue.clear();
        for (auto& r: pending) {
            RecognitionResult result;
            result.error = message;
            r.cb(std::move(result));
        }
    }
};

namespace {
using State = ExternalCommandRecognizer::State;

// ----------------------------------------------------------------------------------------------------------------
// One-shot mode

struct OneShotCall {
    std::shared_ptr<State> state;
    RecognitionCallback cb;
};

void onOneShotFinished(GObject* source, GAsyncResult* res, gpointer data) {
    std::unique_ptr<OneShotCall> call(static_cast<OneShotCall*>(data));
    auto* proc = G_SUBPROCESS(source);

    gchar* out = nullptr;
    gchar* err = nullptr;
    GError* error = nullptr;
    const bool success = g_subprocess_communicate_utf8_finish(proc, res, &out, &err, &error);

    RecognitionResult result;
    if (!success) {
        result.error = error ? error->message : "unknown error";
    } else if (!g_subprocess_get_successful(proc)) {
        result.error = std::string(_("The recognizer exited with an error")) + (err ? std::string(": ") + err : "");
    } else {
        // Use the last non-empty line of the output
        std::string text = trim(out ? out : "");
        const auto nl = text.find_last_of('\n');
        if (nl != std::string::npos) {
            text = trim(text.substr(nl + 1));
        }
        result = ExternalCommandRecognizer::parseAnswer(text);
    }

    if (error) {
        g_error_free(error);
    }
    g_free(out);
    g_free(err);
    g_object_unref(proc);

    if (!call->state->destroyed) {
        call->cb(std::move(result));
    }
}

// ----------------------------------------------------------------------------------------------------------------
// Persistent mode

struct PersistentCall {
    std::shared_ptr<State> state;
};

void sendNext(const std::shared_ptr<State>& state);

void onLineRead(GObject* source, GAsyncResult* res, gpointer data) {
    std::unique_ptr<PersistentCall> call(static_cast<PersistentCall*>(data));
    auto& state = call->state;

    GError* error = nullptr;
    gsize length = 0;
    gchar* line = g_data_input_stream_read_line_finish_utf8(G_DATA_INPUT_STREAM(source), res, &length, &error);

    if (state->destroyed) {
        g_free(line);
        if (error) {
            g_error_free(error);
        }
        return;
    }

    if (!line) {
        std::string message = error ? error->message : _("The recognizer stopped unexpectedly");
        if (error) {
            g_error_free(error);
        }
        state->failAll(message);
        return;
    }

    RecognitionResult result = ExternalCommandRecognizer::parseAnswer(trim(line));
    g_free(line);

    xoj_assert(!state->queue.empty());
    Request request = std::move(state->queue.front());
    state->queue.pop_front();
    state->busy = false;

    request.cb(std::move(result));
    sendNext(state);
}

void onWriteDone(GObject* source, GAsyncResult* res, gpointer data) {
    std::unique_ptr<PersistentCall> call(static_cast<PersistentCall*>(data));
    auto& state = call->state;

    GError* error = nullptr;
    const bool ok = g_output_stream_write_all_finish(G_OUTPUT_STREAM(source), res, nullptr, &error);
    if (state->destroyed) {
        if (error) {
            g_error_free(error);
        }
        return;
    }
    if (!ok) {
        std::string message = error ? error->message : "could not send the ink to the recognizer";
        if (error) {
            g_error_free(error);
        }
        state->failAll(message);
        return;
    }

    g_data_input_stream_read_line_async(state->reader, G_PRIORITY_DEFAULT, state->cancellable, onLineRead,
                                        new PersistentCall{state});
}

void sendNext(const std::shared_ptr<State>& state) {
    if (state->busy || state->queue.empty()) {
        return;
    }

    if (!state->proc) {
        std::string error;
        state->proc = state->spawn(
                static_cast<GSubprocessFlags>(G_SUBPROCESS_FLAGS_STDIN_PIPE | G_SUBPROCESS_FLAGS_STDOUT_PIPE), error);
        if (!state->proc) {
            state->failAll(error);
            return;
        }
        state->reader = g_data_input_stream_new(g_subprocess_get_stdout_pipe(state->proc));
        g_data_input_stream_set_newline_type(state->reader, G_DATA_STREAM_NEWLINE_TYPE_ANY);
    }

    state->busy = true;
    const std::string& input = state->queue.front().input;
    g_output_stream_write_all_async(g_subprocess_get_stdin_pipe(state->proc), input.data(), input.size(),
                                    G_PRIORITY_DEFAULT, state->cancellable, onWriteDone, new PersistentCall{state});
}
}  // namespace

ExternalCommandRecognizer::ExternalCommandRecognizer(std::vector<std::string> argv, bool persistent, std::string name):
        state(std::make_shared<State>()), name(std::move(name)) {
    state->argv = std::move(argv);
    state->persistent = persistent;
}

ExternalCommandRecognizer::~ExternalCommandRecognizer() {
    state->destroyed = true;
    g_cancellable_cancel(state->cancellable);
    state->queue.clear();
    state->resetProcess();
}

auto ExternalCommandRecognizer::getName() const -> std::string { return name; }

auto ExternalCommandRecognizer::serializeInk(const std::vector<InkStroke>& strokes, const std::string& language)
        -> std::string {
    std::ostringstream oss;
    oss.imbue(std::locale::classic());  // always use '.' as decimal separator
    oss << "XOURNALPP-INK 1\n";
    oss << "LANGUAGE " << language << "\n";
    oss << "STROKES " << strokes.size() << "\n";
    for (const auto& stroke: strokes) {
        oss << "POINTS " << stroke.size() << "\n";
        for (const auto& p: stroke) {
            oss << p.x << " " << p.y << "\n";
        }
    }
    oss << "END\n";
    return oss.str();
}

auto ExternalCommandRecognizer::parseAnswer(const std::string& answer) -> RecognitionResult {
    RecognitionResult result;
    if (answer.rfind("ERR", 0) == 0) {
        result.error = trim(answer.substr(3));
        if (result.error.empty()) {
            result.error = _("The recognizer reported an error");
        }
        return result;
    }
    result.ok = true;
    result.text = answer.rfind("OK", 0) == 0 ? trim(answer.substr(2)) : trim(answer);
    return result;
}

void ExternalCommandRecognizer::recognize(std::vector<InkStroke> strokes, const std::string& language,
                                          RecognitionCallback cb) {
    std::string input = serializeInk(strokes, language);

    if (state->persistent) {
        state->queue.push_back(Request{std::move(input), std::move(cb)});
        sendNext(state);
        return;
    }

    std::string error;
    GSubprocess* proc = state->spawn(static_cast<GSubprocessFlags>(G_SUBPROCESS_FLAGS_STDIN_PIPE |
                                                                   G_SUBPROCESS_FLAGS_STDOUT_PIPE |
                                                                   G_SUBPROCESS_FLAGS_STDERR_PIPE),
                                     error);
    if (!proc) {
        RecognitionResult result;
        result.error = error;
        cb(std::move(result));
        return;
    }
    g_subprocess_communicate_utf8_async(proc, input.c_str(), state->cancellable, onOneShotFinished,
                                        new OneShotCall{state, std::move(cb)});
}

}  // namespace xoj::ocr
