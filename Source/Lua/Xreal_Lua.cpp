#include "Lua/Xreal_Lua.h"

#include "Tracking/XrealLink.h"
#include "Stereo/XrealStereo.h"
#include "Control/XrealControl.h"
#include "Camera/XrealCamera.h"
#include "Camera/XrealColorCamera.h"
#include "Camera/XrealCameraTexture.h"

#include "LuaBindings/Asset_Lua.h"
#include "Assets/Texture.h"

#include "LuaBindings/Node3d_Lua.h"
#include "LuaBindings/LuaUtils.h"

#if LUA_ENABLED

int XrealHead3D_Lua::Recenter(lua_State* L)
{
    XrealHead3D* head = CHECK_XREAL_HEAD_3D(L, 1);
    head->Recenter();
    return 0;
}

int XrealHead3D_Lua::IsTracking(lua_State* L)
{
    XrealHead3D* head = CHECK_XREAL_HEAD_3D(L, 1);
    lua_pushboolean(L, head->IsTracking() ? 1 : 0);
    return 1;
}

void XrealHead3D_Lua::Bind()
{
    lua_State* L = GetLua();
    const int startTop = lua_gettop(L);

    int mtIndex = CreateClassMetatable(
        XREAL_HEAD_3D_LUA_NAME,
        XREAL_HEAD_3D_LUA_FLAG,
        NODE_3D_LUA_NAME);

    Node_Lua::BindCommon(L, mtIndex);

    REGISTER_TABLE_FUNC(L, mtIndex, Recenter);
    REGISTER_TABLE_FUNC(L, mtIndex, IsTracking);

    lua_pop(L, 1);
    OCT_ASSERT(lua_gettop(L) == startTop);
}

int Xreal_Lua::IsSupported(lua_State* L)
{
    lua_pushboolean(L, XrealLink::IsSupported() ? 1 : 0);
    return 1;
}

int Xreal_Lua::Connect(lua_State* /*L*/)
{
    XrealLink::Start();
    return 0;
}

int Xreal_Lua::Disconnect(lua_State* /*L*/)
{
    XrealLink::Stop();
    return 0;
}

int Xreal_Lua::IsTracking(lua_State* L)
{
    lua_pushboolean(L, XrealLink::IsTracking() ? 1 : 0);
    return 1;
}

int Xreal_Lua::Recenter(lua_State* /*L*/)
{
    XrealLink::Recenter();
    return 0;
}

int Xreal_Lua::GetAngles(lua_State* L)
{
    const float toDegrees = 57.29577951f;
    const Xreal::HeadAngles angles = Xreal::ToAngles(XrealLink::GetView());
    lua_pushnumber(L, lua_Number(angles.mYaw * toDegrees));
    lua_pushnumber(L, lua_Number(angles.mPitch * toDegrees));
    lua_pushnumber(L, lua_Number(angles.mRoll * toDegrees));
    return 3;
}

int Xreal_Lua::GetSampleRate(lua_State* L)
{
    lua_pushinteger(L, lua_Integer(XrealLink::GetSampleRate()));
    return 1;
}

int Xreal_Lua::GetStatus(lua_State* L)
{
    lua_pushstring(L, XrealLink::GetStatus().c_str());
    return 1;
}

int Xreal_Lua::SetHost(lua_State* L)
{
    const char* host = CHECK_STRING(L, 1);
    XrealLink::SetHost(host != nullptr ? host : "");
    return 0;
}

int Xreal_Lua::HasStereo(lua_State* L)
{
    lua_pushboolean(L, XrealStereo::IsAvailable() ? 1 : 0);
    return 1;
}

int Xreal_Lua::SetStereo(lua_State* L)
{
    luaL_checktype(L, 1, LUA_TBOOLEAN);
    XrealStereo::SetEnabled(lua_toboolean(L, 1) != 0);
    return 0;
}

int Xreal_Lua::IsStereo(lua_State* L)
{
    lua_pushboolean(L, XrealStereo::IsEnabled() ? 1 : 0);
    return 1;
}

int Xreal_Lua::SetHalfSbs(lua_State* L)
{
    luaL_checktype(L, 1, LUA_TBOOLEAN);
    XrealStereo::SetHalfWidth(lua_toboolean(L, 1) != 0);
    return 0;
}

int Xreal_Lua::IsHalfSbs(lua_State* L)
{
    lua_pushboolean(L, XrealStereo::IsHalfWidth() ? 1 : 0);
    return 1;
}

int Xreal_Lua::SetEyeSeparation(lua_State* L)
{
    XrealStereo::SetEyeSeparation(float(luaL_checknumber(L, 1)));
    return 0;
}

int Xreal_Lua::GetEyeSeparation(lua_State* L)
{
    lua_pushnumber(L, lua_Number(XrealStereo::GetEyeSeparation()));
    return 1;
}

int Xreal_Lua::SetConvergence(lua_State* L)
{
    XrealStereo::SetConvergence(float(luaL_checknumber(L, 1)));
    return 0;
}

int Xreal_Lua::GetConvergence(lua_State* L)
{
    lua_pushnumber(L, lua_Number(XrealStereo::GetConvergence()));
    return 1;
}

int Xreal_Lua::SetGlassesFullSbs(lua_State* L)
{
    luaL_checktype(L, 1, LUA_TBOOLEAN);
    XrealControl::SetFullSbs(lua_toboolean(L, 1) != 0);
    return 0;
}

int Xreal_Lua::SetGlassesBrightness(lua_State* L)
{
    XrealControl::SetBrightness(int(luaL_checkinteger(L, 1)));
    return 0;
}

int Xreal_Lua::RefreshGlassesMode(lua_State* /*L*/)
{
    XrealControl::Refresh();
    return 0;
}

int Xreal_Lua::GetGlassesMode(lua_State* L)
{
    lua_pushinteger(L, lua_Integer(XrealControl::GetInputMode()));
    lua_pushinteger(L, lua_Integer(XrealControl::GetEdidIndex()));
    return 2;
}

int Xreal_Lua::GetControlStatus(lua_State* L)
{
    lua_pushstring(L, XrealControl::GetStatus().c_str());
    return 1;
}

int Xreal_Lua::StartCamera(lua_State* /*L*/)
{
    XrealCamera::Start();
    return 0;
}

int Xreal_Lua::StopCamera(lua_State* /*L*/)
{
    XrealCamera::Stop();
    // Let go of the texture too. The engine frees temporary textures when play stops, and a
    // reference kept past that would point at freed memory.
    XrealCameraTexture::Release();
    return 0;
}

int Xreal_Lua::GetCameraTexture(lua_State* L)
{
    // A real nil while there is no picture, so scripts can test for it. Asset_Lua::Create
    // would hand back an empty asset wrapper, which is not nil and not a Texture either.
    Texture* texture = XrealCameraTexture::Get();
    if (texture == nullptr)
    {
        lua_pushnil(L);
    }
    else
    {
        Asset_Lua::Create(L, texture);
    }
    return 1;
}

int Xreal_Lua::GetCameraFrameRate(lua_State* L)
{
    lua_pushinteger(L, lua_Integer(XrealCamera::GetFrameRate()));
    return 1;
}

int Xreal_Lua::GetCameraStatus(lua_State* L)
{
    lua_pushstring(L, XrealCamera::GetStatus().c_str());
    return 1;
}

int Xreal_Lua::RequestCameraStart(lua_State* /*L*/)
{
    XrealControl::RequestCameraStart();
    return 0;
}

int Xreal_Lua::SetCameraTurns(lua_State* L)
{
    XrealCamera::SetQuarterTurns(int(luaL_checkinteger(L, 1)));
    return 0;
}

int Xreal_Lua::HasColorCamera(lua_State* L)
{
    lua_pushboolean(L, XrealColorCamera::IsSupported() ? 1 : 0);
    return 1;
}

int Xreal_Lua::StartColorCamera(lua_State* /*L*/)
{
    XrealColorCamera::Start();
    return 0;
}

int Xreal_Lua::StopColorCamera(lua_State* /*L*/)
{
    XrealColorCamera::Stop();
    // As with the other camera, the texture must not outlive what feeds it.
    XrealCameraTexture::Release();
    return 0;
}

int Xreal_Lua::GetColorCameraStatus(lua_State* L)
{
    lua_pushstring(L, XrealColorCamera::GetStatus().c_str());
    return 1;
}

int Xreal_Lua::GetColorCameraFrameRate(lua_State* L)
{
    lua_pushinteger(L, lua_Integer(XrealColorCamera::GetFrameRate()));
    return 1;
}

int Xreal_Lua::SetColorCameraShrink(lua_State* L)
{
    XrealColorCamera::SetShrink(int(luaL_checkinteger(L, 1)));
    return 0;
}

void Xreal_Lua::Bind()
{
    lua_State* L = GetLua();
    const int startTop = lua_gettop(L);

    lua_newtable(L);
    int tableIdx = lua_gettop(L);

    REGISTER_TABLE_FUNC(L, tableIdx, IsSupported);
    REGISTER_TABLE_FUNC(L, tableIdx, Connect);
    REGISTER_TABLE_FUNC(L, tableIdx, Disconnect);
    REGISTER_TABLE_FUNC(L, tableIdx, IsTracking);
    REGISTER_TABLE_FUNC(L, tableIdx, Recenter);
    REGISTER_TABLE_FUNC(L, tableIdx, GetAngles);
    REGISTER_TABLE_FUNC(L, tableIdx, GetSampleRate);
    REGISTER_TABLE_FUNC(L, tableIdx, GetStatus);
    REGISTER_TABLE_FUNC(L, tableIdx, SetHost);
    REGISTER_TABLE_FUNC(L, tableIdx, HasStereo);
    REGISTER_TABLE_FUNC(L, tableIdx, SetStereo);
    REGISTER_TABLE_FUNC(L, tableIdx, IsStereo);
    REGISTER_TABLE_FUNC(L, tableIdx, SetHalfSbs);
    REGISTER_TABLE_FUNC(L, tableIdx, IsHalfSbs);
    REGISTER_TABLE_FUNC(L, tableIdx, SetEyeSeparation);
    REGISTER_TABLE_FUNC(L, tableIdx, GetEyeSeparation);
    REGISTER_TABLE_FUNC(L, tableIdx, SetConvergence);
    REGISTER_TABLE_FUNC(L, tableIdx, GetConvergence);
    REGISTER_TABLE_FUNC(L, tableIdx, SetGlassesFullSbs);
    REGISTER_TABLE_FUNC(L, tableIdx, SetGlassesBrightness);
    REGISTER_TABLE_FUNC(L, tableIdx, RefreshGlassesMode);
    REGISTER_TABLE_FUNC(L, tableIdx, GetGlassesMode);
    REGISTER_TABLE_FUNC(L, tableIdx, GetControlStatus);
    REGISTER_TABLE_FUNC(L, tableIdx, StartCamera);
    REGISTER_TABLE_FUNC(L, tableIdx, StopCamera);
    REGISTER_TABLE_FUNC(L, tableIdx, GetCameraTexture);
    REGISTER_TABLE_FUNC(L, tableIdx, GetCameraFrameRate);
    REGISTER_TABLE_FUNC(L, tableIdx, GetCameraStatus);
    REGISTER_TABLE_FUNC(L, tableIdx, RequestCameraStart);
    REGISTER_TABLE_FUNC(L, tableIdx, SetCameraTurns);
    REGISTER_TABLE_FUNC(L, tableIdx, HasColorCamera);
    REGISTER_TABLE_FUNC(L, tableIdx, StartColorCamera);
    REGISTER_TABLE_FUNC(L, tableIdx, StopColorCamera);
    REGISTER_TABLE_FUNC(L, tableIdx, GetColorCameraStatus);
    REGISTER_TABLE_FUNC(L, tableIdx, GetColorCameraFrameRate);
    REGISTER_TABLE_FUNC(L, tableIdx, SetColorCameraShrink);

    lua_setglobal(L, "Xreal");
    OCT_ASSERT(lua_gettop(L) == startTop);
}

#endif
