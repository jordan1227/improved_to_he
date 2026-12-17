// NLC ( SSS 24 ): per-frame values for the temporal passes and the ripple simulation, bound by a global binder
// ( Blender_Recorder_StandartBinding.cpp ). One declaration for every header that needs it.

#ifndef SSFX_TIMEDELTA_H
#define SSFX_TIMEDELTA_H

// x = frame time ( s ), y = frame counter, z = ssfx_docc_v24, w = 1 while the rain ripple simulation runs
uniform float4 ssfx_timedelta;

#endif // SSFX_TIMEDELTA_H
