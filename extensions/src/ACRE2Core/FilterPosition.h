#pragma once

#include "compat.h"
#include "Types.h"
#include "Macros.h"
#include "SoundMixdownEffect.h"

#if ACRE_ENABLE_DIRECTX
#include <x3daudio.h>
using AcrePositionVector = X3DAUDIO_VECTOR;
#else
struct AcrePositionVector {
    float x;
    float y;
    float z;
};
#endif

class CFilterPosition
{
public:
    CFilterPosition(void);
    ~CFilterPosition(void);

    acre::Result process(short* samples, int sampleCount, int channels, const unsigned int speakerMask, CSoundMixdownEffect *params);

    AcrePositionVector getUpVector(AcrePositionVector inVector);

    unsigned int getChannelMask(const unsigned int channelMask);

private:
#if ACRE_ENABLE_DIRECTX
    X3DAUDIO_HANDLE p_X3DInstance;
#endif
    BOOL p_IsInitialized;
};
