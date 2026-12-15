#include <pipewire/impl.h>
#include <pipewire/pipewire.h>
#include <spa/utils/json.h>

#include <array>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

constexpr std::string_view sinkName = "fxsound_linux.dry_sink";
constexpr std::string_view playbackName = "fxsound_linux.dry_playback";
constexpr std::size_t maxTargetLength = 255;

struct RouteState {
    pw_main_loop* loop;
    std::string_view target;
    uint32_t targetId = PW_ID_ANY;
    int initialSync = -1;
    bool sinkExists = false;
    bool ready = false;
    bool failed = false;

    void fail(const char* message)
    {
        std::cerr << message << '\n';
        failed = true;
        pw_main_loop_quit(loop);
    }
};

void onSignal(void* data, int)
{
    pw_main_loop_quit(static_cast<RouteState*>(data)->loop);
}

void onGlobal(void* data, uint32_t id, uint32_t, const char* type, uint32_t,
              const spa_dict* properties)
{
    if (std::strcmp(type, PW_TYPE_INTERFACE_Node) != 0 || !properties)
        return;

    auto& state = *static_cast<RouteState*>(data);
    const auto* name = spa_dict_lookup(properties, PW_KEY_NODE_NAME);
    const auto* mediaClass = spa_dict_lookup(properties, PW_KEY_MEDIA_CLASS);
    if (!name || !mediaClass || std::strcmp(mediaClass, "Audio/Sink") != 0)
        return;

    if (!state.ready && name == sinkName)
        state.sinkExists = true;
    if (!state.ready && name == state.target)
        state.targetId = id;
}

void onRemove(void* data, uint32_t id)
{
    auto& state = *static_cast<RouteState*>(data);
    if (state.targetId != id)
        return;
    state.targetId = PW_ID_ANY;
    if (state.ready)
        state.fail("Output device disappeared. The dry route has been stopped.");
}

void onDone(void* data, uint32_t id, int sequence)
{
    auto& state = *static_cast<RouteState*>(data);
    if (id == PW_ID_CORE && sequence == state.initialSync)
        pw_main_loop_quit(state.loop);
}

void onError(void* data, uint32_t id, int, int error, const char* message)
{
    if (id == PW_ID_CORE && error == -EPIPE)
        static_cast<RouteState*>(data)->fail(message);
}

std::string moduleArguments(std::string_view target)
{
    const std::string name(target);
    // An arbitrary node name can contain characters that have meaning in SPA JSON.
    std::array<char, maxTargetLength * 6 + 3> quoted{};
    spa_json_encode_string(quoted.data(), quoted.size(), name.c_str());

    std::string config = R"(
        audio.position = [ FL FR ]
        capture.props = {
            node.name = "fxsound_linux.dry_sink"
            node.description = "FxSound Linux Dry Route"
            media.class = "Audio/Sink"
            node.virtual = true
            priority.session = 1
        }
        playback.props = {
            node.name = "fxsound_linux.dry_playback"
            node.description = "FxSound Linux Dry Playback"
            node.autoconnect = true
            node.dont-fallback = true
            node.dont-reconnect = true
            node.passive = true
            target.object = )";
    config += quoted.data();
    config += "\n}";
    return config;
}

int run(const std::string& target)
{
    std::unique_ptr<pw_main_loop, decltype(&pw_main_loop_destroy)> loop(
        pw_main_loop_new(nullptr), pw_main_loop_destroy);
    if (!loop)
        throw std::runtime_error("Could not allocate a PipeWire main loop");

    RouteState state{loop.get(), target};
    auto* eventLoop = pw_main_loop_get_loop(loop.get());
    if (!pw_loop_add_signal(eventLoop, SIGINT, onSignal, &state)
        || !pw_loop_add_signal(eventLoop, SIGTERM, onSignal, &state))
        throw std::runtime_error("Could not register shutdown signals");

    pw_core_events coreEvents{};
    coreEvents.version = PW_VERSION_CORE_EVENTS;
    coreEvents.done = onDone;
    coreEvents.error = onError;
    pw_registry_events registryEvents{};
    registryEvents.version = PW_VERSION_REGISTRY_EVENTS;
    registryEvents.global = onGlobal;
    registryEvents.global_remove = onRemove;
    spa_hook coreListener{};
    spa_hook registryListener{};

    std::unique_ptr<pw_context, decltype(&pw_context_destroy)> context(
        pw_context_new(eventLoop, nullptr, 0), pw_context_destroy);
    if (!context)
        throw std::runtime_error("Could not create a PipeWire context");
    auto* core = pw_context_connect(context.get(), nullptr, 0);
    if (!core)
        throw std::runtime_error("Could not connect to the PipeWire session");

    pw_core_add_listener(core, &coreListener, &coreEvents, &state);
    auto* registry = pw_core_get_registry(core, PW_VERSION_REGISTRY, 0);
    if (!registry)
        throw std::runtime_error("Could not open the PipeWire registry");
    pw_registry_add_listener(registry, &registryListener, &registryEvents, &state);
    state.initialSync = pw_core_sync(core, PW_ID_CORE, 0);
    if (state.initialSync < 0 || pw_main_loop_run(loop.get()) < 0 || state.failed)
        throw std::runtime_error("Could not read the PipeWire graph");
    if (state.sinkExists)
        throw std::runtime_error("The dry sink already exists");
    if (state.targetId == PW_ID_ANY)
        throw std::runtime_error("No PipeWire output with node.name " + target);

    const auto config = moduleArguments(target);
    if (!pw_context_load_module(context.get(), "libpipewire-module-loopback", config.c_str(), nullptr))
        throw std::runtime_error("Could not create the PipeWire dry route");

    state.ready = true;
    std::cout << "Select " << sinkName << " for test playback. Output: " << target << std::endl;
    return pw_main_loop_run(loop.get()) < 0 || state.failed ? 1 : 0;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        std::cout << "Usage: fxsound-linux-route OUTPUT_NODE_NAME\n";
        return 0;
    }
    if (argc != 2 || std::string_view(argv[1]).empty()
        || std::strlen(argv[1]) > maxTargetLength
        || argv[1] == sinkName || argv[1] == playbackName) {
        std::cerr << "Specify a physical or test output node.name. Use --help for usage.\n";
        return 2;
    }

    pw_init(nullptr, nullptr);
    int status = 1;
    try {
        status = run(argv[1]);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
    }
    pw_deinit();
    return status;
}
