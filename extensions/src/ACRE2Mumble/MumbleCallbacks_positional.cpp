#include "Engine.h"
#include "MumbleFunctions.h"
#include "Types.h"
#include "compat.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <string>

bool acre_mumble_isPluginInitialized();
bool acre_mumble_isPositionalEnabled();

namespace {
    struct Vec3 {
        float x;
        float y;
        float z;
    };

    std::atomic_bool g_positionalActive{false};
    std::mutex g_positionalMutex;
    std::string g_context;
    std::string g_identity;

    constexpr float kPi = 3.14159265358979323846F;
    constexpr float kMinimumVectorLength = 0.0001F;
    constexpr char kContextPrefix[] = "acre2";

    float clampFloat(float value, float lo, float hi) {
        return std::max(lo, std::min(value, hi));
    }

    Vec3 normalize(Vec3 vector) {
        const float length = std::sqrt((vector.x * vector.x) + (vector.y * vector.y) + (vector.z * vector.z));
        if (length <= kMinimumVectorLength) {
            return {0.0F, 1.0F, 0.0F};
        }

        return {vector.x / length, vector.y / length, vector.z / length};
    }

    Vec3 upFromForward(Vec3 forward) {
        forward = normalize(forward);

        const float elev = std::asin(clampFloat(forward.y, -1.0F, 1.0F)) + (kPi / 2.0F);
        const float dir = std::atan2(forward.x, forward.z);

        return normalize({
          std::cos(elev) * std::sin(dir),
          std::sin(elev),
          std::cos(elev) * std::cos(dir)});
    }

    void writeVec(float *out, Vec3 vector) {
        out[0] = vector.x;
        out[1] = vector.y;
        out[2] = vector.z;
    }

    void zeroVec(float *out) {
        out[0] = 0.0F;
        out[1] = 0.0F;
        out[2] = 0.0F;
    }

    bool validOutputPointers(float *avatarPos,
                             float *avatarDir,
                             float *avatarAxis,
                             float *cameraPos,
                             float *cameraDir,
                             float *cameraAxis,
                             const char **context,
                             const char **identity) {
        return avatarPos && avatarDir && avatarAxis && cameraPos && cameraDir && cameraAxis && context && identity;
    }

    void zeroAll(float *avatarPos,
                 float *avatarDir,
                 float *avatarAxis,
                 float *cameraPos,
                 float *cameraDir,
                 float *cameraAxis,
                 const char **context,
                 const char **identity) {
        zeroVec(avatarPos);
        zeroVec(avatarDir);
        zeroVec(avatarAxis);
        zeroVec(cameraPos);
        zeroVec(cameraDir);
        zeroVec(cameraAxis);
        *context = nullptr;
        *identity = nullptr;
    }
}

uint8_t mumble_initPositionalData(const char *const *programNames, const uint64_t *programPIDs, size_t programCount) {
    (void) programNames;
    (void) programPIDs;
    (void) programCount;

    if (!acre_mumble_isPositionalEnabled()) {
        return MUMBLE_PDEC_ERROR_PERM;
    }

    if (!acre_mumble_isPluginInitialized()) {
        return MUMBLE_PDEC_ERROR_TEMP;
    }

    g_positionalActive.store(true, std::memory_order_release);
    return MUMBLE_PDEC_OK;
}

bool mumble_fetchPositionalData(float *avatarPos,
                                float *avatarDir,
                                float *avatarAxis,
                                float *cameraPos,
                                float *cameraDir,
                                float *cameraAxis,
                                const char **context,
                                const char **identity) {
    if (!validOutputPointers(avatarPos, avatarDir, avatarAxis, cameraPos, cameraDir, cameraAxis, context, identity)) {
        return false;
    }

    if (!acre_mumble_isPositionalEnabled() || !g_positionalActive.load(std::memory_order_acquire)) {
        zeroAll(avatarPos, avatarDir, avatarAxis, cameraPos, cameraDir, cameraAxis, context, identity);
        return false;
    }

    auto *engine = CEngine::getInstance();
    auto *self = engine ? engine->getSelf() : nullptr;
    auto *game = engine ? engine->getGameServer() : nullptr;
    auto *client = engine ? engine->getClient() : nullptr;

    if (!engine || !self || !game || !game->getConnected() || !client) {
        zeroAll(avatarPos, avatarDir, avatarAxis, cameraPos, cameraDir, cameraAxis, context, identity);
        return false;
    }

    const auto positionValue = self->getWorldPosition();
    const auto directionValue = self->getHeadVector();

    const Vec3 position{positionValue.x, positionValue.y, positionValue.z};
    const Vec3 direction = normalize({directionValue.x, directionValue.y, directionValue.z});
    const Vec3 axis = upFromForward(direction);

    writeVec(avatarPos, position);
    writeVec(cameraPos, position);
    writeVec(avatarDir, direction);
    writeVec(cameraDir, direction);
    writeVec(avatarAxis, axis);
    writeVec(cameraAxis, axis);

    std::lock_guard<std::mutex> lock(g_positionalMutex);

    std::string server = client->getUniqueId();
    std::string channel = client->getChannelUniqueID();
    if (server.empty()) {
        server = "unknown-server";
    }
    if (channel.empty()) {
        channel = "unknown-channel";
    }

    g_context = "server=" + server + ";channel=" + channel;
    g_identity = "acre2-id=" + std::to_string(self->getId());

    *context = g_context.c_str();
    *identity = g_identity.c_str();

    return true;
}

void mumble_shutdownPositionalData() {
    g_positionalActive.store(false, std::memory_order_release);

    std::lock_guard<std::mutex> lock(g_positionalMutex);
    g_context.clear();
    g_identity.clear();
}

MumbleStringWrapper mumble_getPositionalDataContextPrefix() {
    MumbleStringWrapper wrapper;
    wrapper.data = kContextPrefix;
    wrapper.size = sizeof(kContextPrefix) - 1U;
    wrapper.needsReleasing = false;

    return wrapper;
}
