#pragma once

#include "EngineTypes.h"
#include "Log.h"
#include "Engine.h"

#include "Nodes/XrealHead3D.h"

#include "LuaBindings/Node_Lua.h"
#include "LuaBindings/LuaUtils.h"

#if LUA_ENABLED

// Must match DECLARE_NODE(XrealHead3D, Node3D)'s class name so scripts attached to the node
// resolve their metatable.
#define XREAL_HEAD_3D_LUA_NAME "XrealHead3D"
#define XREAL_HEAD_3D_LUA_FLAG "cfXrealHead3D"
#define CHECK_XREAL_HEAD_3D(L, arg) static_cast<XrealHead3D*>( \
    CheckNodeLuaType(L, arg, XREAL_HEAD_3D_LUA_NAME, XREAL_HEAD_3D_LUA_FLAG))

// Methods on an XrealHead3D node:  head:Recenter()  head:IsTracking()
struct XrealHead3D_Lua
{
    static int Recenter(lua_State* L);
    static int IsTracking(lua_State* L);

    static void Bind();
};

// The global `Xreal` table, usable from any script with or without a head node:
//
//   Xreal.IsSupported()     false on platforms the glasses cannot reach
//   Xreal.Connect()         start looking for the glasses (keeps trying until Disconnect)
//   Xreal.Disconnect()
//   Xreal.IsTracking()      true while head movement is arriving
//   Xreal.Recenter()        make the current heading "straight ahead"
//   Xreal.GetAngles()       yaw, pitch, roll in degrees: left, up and left-shoulder positive
//   Xreal.GetSampleRate()   motion readings in the last second, about 1000 when healthy
//   Xreal.GetStatus()       one line saying what the link is doing or what went wrong
//   Xreal.SetHost(address)  dial the simulator instead of the glasses, e.g. "127.0.0.1"; "" undoes it
//
// Stereo 3D, for the glasses' side-by-side 3D mode:
//
//   Xreal.HasStereo()            false where the engine cannot draw it (consoles, the editor for now)
//   Xreal.SetStereo(on)          draw the scene and UI once per eye, side by side
//   Xreal.IsStereo()
//   Xreal.SetHalfSbs(on)         true for the glasses' Half SBS mode, false for Full SBS
//   Xreal.IsHalfSbs()
//   Xreal.SetEyeSeparation(n)    world units between the eyes; 0.064 for metres
//   Xreal.GetEyeSeparation()
//   Xreal.SetConvergence(n)      world units to the depth of the glasses' virtual screen
//   Xreal.GetConvergence()
//
// Asking the glasses to do things. These need the glasses connected and are sent in the
// background, so the result shows up a moment later:
//
//   Xreal.SetGlassesFullSbs(on)  true = Full SBS (3840x1080), false = 2D. Half SBS has no
//                                known request and stays a menu choice.
//   Xreal.SetGlassesBrightness(n)   0 to 9
//   Xreal.RefreshGlassesMode()   ask the glasses what mode they are in
//   Xreal.GetGlassesMode()       3D mode, picture format; -1 each until known
//   Xreal.GetControlStatus()     how the last request went
//
// The glasses' tracking camera, which needs the XREAL Eye attached and the glasses in their own
// Anchor mode. Small and greyscale (504x378):
//
//   Xreal.StartCamera()          start listening for the picture
//   Xreal.StopCamera()
//   Xreal.GetCameraTexture()     a Texture, or nil until the first frame arrives
//   Xreal.GetCameraFrameRate()   frames in the last second
//   Xreal.GetCameraStatus()      what the camera connection is doing
//   Xreal.SetCameraTurns(n)      quarter turns clockwise to make the picture upright; 1 by default
//
// The XREAL Eye's colour camera, 1280x720 video. Android only for now. It shows up through
// the same Xreal.GetCameraTexture():
//
//   Xreal.HasColorCamera()       false where it cannot be decoded
//   Xreal.StartColorCamera()
//   Xreal.StopColorCamera()
//   Xreal.GetColorCameraStatus()
//   Xreal.GetColorCameraFrameRate()
//   Xreal.SetColorCameraShrink(n)   hand out every nth pixel each way; 2 by default
//   Xreal.RequestCameraStart()   ask the glasses to start the camera. Experimental: see
//                                XrealControl.h for what is known to go wrong
struct Xreal_Lua
{
    static int IsSupported(lua_State* L);
    static int Connect(lua_State* L);
    static int Disconnect(lua_State* L);
    static int IsTracking(lua_State* L);
    static int Recenter(lua_State* L);
    static int GetAngles(lua_State* L);
    static int GetSampleRate(lua_State* L);
    static int GetStatus(lua_State* L);
    static int SetHost(lua_State* L);
    static int HasStereo(lua_State* L);
    static int SetStereo(lua_State* L);
    static int IsStereo(lua_State* L);
    static int SetHalfSbs(lua_State* L);
    static int IsHalfSbs(lua_State* L);
    static int SetEyeSeparation(lua_State* L);
    static int GetEyeSeparation(lua_State* L);
    static int SetConvergence(lua_State* L);
    static int GetConvergence(lua_State* L);
    static int SetGlassesFullSbs(lua_State* L);
    static int SetGlassesBrightness(lua_State* L);
    static int RefreshGlassesMode(lua_State* L);
    static int GetGlassesMode(lua_State* L);
    static int GetControlStatus(lua_State* L);
    static int StartCamera(lua_State* L);
    static int StopCamera(lua_State* L);
    static int GetCameraTexture(lua_State* L);
    static int GetCameraFrameRate(lua_State* L);
    static int GetCameraStatus(lua_State* L);
    static int RequestCameraStart(lua_State* L);
    static int SetCameraTurns(lua_State* L);
    static int HasColorCamera(lua_State* L);
    static int StartColorCamera(lua_State* L);
    static int StopColorCamera(lua_State* L);
    static int GetColorCameraStatus(lua_State* L);
    static int GetColorCameraFrameRate(lua_State* L);
    static int SetColorCameraShrink(lua_State* L);

    static void Bind();
};

#endif
