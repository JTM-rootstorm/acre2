#include "Engine.h"
#include "Log.h"
#include "MumbleClient.h"
#include "MumbleCommandServer.h"
#include "MumbleFunctions.h"
#include "MumbleEventLoop.h"
#include "compat.h"
#include "helpers.h"

#include <atomic>

#define FROM_PIPENAME "\\\\.\\pipe\\acre_comm_pipe_fromTS"
#define TO_PIPENAME   "\\\\.\\pipe\\acre_comm_pipe_toTS"

extern MumbleAPI_v_1_0_x mumAPI;
mumble_connection_t activeConnection = -1;
mumble_plugin_id_t pluginID          = -1;

namespace {
    std::atomic_bool g_mumblePluginInitialized{false};
    std::atomic_bool g_mumblePositionalEnabled{true};
}

bool acre_mumble_isPluginInitialized() {
    return g_mumblePluginInitialized.load(std::memory_order_acquire);
}

bool acre_mumble_isPositionalEnabled() {
    return g_mumblePositionalEnabled.load(std::memory_order_acquire);
}

uint32_t mumble_getFeatures() {
    uint32_t features = MUMBLE_FEATURE_AUDIO;
    if (acre_mumble_isPositionalEnabled()) {
        features |= MUMBLE_FEATURE_POSITIONAL;
    }
    return features;
}

uint32_t mumble_deactivateFeatures(uint32_t features) {
    uint32_t cannotDisable = MUMBLE_FEATURE_NONE;

    if (features & MUMBLE_FEATURE_POSITIONAL) {
        g_mumblePositionalEnabled.store(false, std::memory_order_release);
    }

    if (features & MUMBLE_FEATURE_AUDIO) {
        cannotDisable |= MUMBLE_FEATURE_AUDIO;
    }

    return cannotDisable;
}

void mumble_registerAPIFunctions(void *apiStruct) {
    mumAPI = MUMBLE_API_CAST(apiStruct);
}

mumble_error_t mumble_init(mumble_plugin_id_t id) {
    pluginID = id;

    acre::MumbleEventLoop::getInstance().start();

    if (mumAPI.getActiveServerConnection(pluginID, &activeConnection) != MUMBLE_STATUS_OK) {
        activeConnection = -1;
    }

    CEngine::getInstance()->initialize(new CMumbleClient(), new CMumbleCommandServer(), FROM_PIPENAME, TO_PIPENAME);
    g_mumblePluginInitialized.store(true, std::memory_order_release);

    // if PluginID was already loaded.
    if (pluginID != -1) {
        ((CMumbleCommandServer*)CEngine::getInstance()->getExternalServer())->setCommandId(pluginID);
    }

    if (activeConnection != -1) {
        // we are activating while connected, call it
        // virtualize a connect event
        mumble_onServerSynchronized(activeConnection);
    }

    return MUMBLE_STATUS_OK;
}

void mumble_onServerSynchronized(mumble_connection_t connection) {
    acre::MumbleEventLoop::getInstance().queue([connection]() {
        activeConnection = connection;

        // set ID on every new connection
        acre::id_t clientId = 0;
        mumAPI.getLocalUserID(pluginID, activeConnection, (mumble_userid_t*)&clientId);
        CEngine::getInstance()->getSelf()->setId(clientId);
        CEngine::getInstance()->getExternalServer()->setId(clientId);

        // subscribe to all channels to receive event
        if (CEngine::getInstance()->getClient()->getState() != acre::State::running) {
            CEngine::getInstance()->getClient()->start(static_cast<acre::id_t>(clientId));
        }
    });
}

void mumble_onServerDisconnected(mumble_connection_t connection) {
    acre::MumbleEventLoop::getInstance().queue([connection]() {
        activeConnection = -1;

        if ((CEngine::getInstance()->getClient()->getState() != acre::State::stopped) &&
            (CEngine::getInstance()->getClient()->getState() != acre::State::stopping)) {
            CEngine::getInstance()->getClient()->stop();
        }
    });
}

void mumble_shutdown() {
    g_mumblePluginInitialized.store(false, std::memory_order_release);

    acre::MumbleEventLoop::getInstance().queue([]() {
        if ((CEngine::getInstance()->getClient()->getState() != acre::State::stopped) &&
            (CEngine::getInstance()->getClient()->getState() != acre::State::stopping)) {
            CEngine::getInstance()->getClient()->stop();
        }
        CEngine::getInstance()->stop();
    });

    acre::MumbleEventLoop::getInstance().stop();
}

void mumble_releaseResource(const void *) {
    // Nothing to do here since we never pass allocated resourced to Mumble
    // that needed freeing
    LOG("ERROR: Unexpectedly called mumble_releaseResource");
}
