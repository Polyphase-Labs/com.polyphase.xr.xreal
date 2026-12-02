/**
 * @file XrealAddon.cpp
 * @brief Native addon: com.polyphase.xr.xreal — entry point.
 *
 * Head tracking for XREAL One-series glasses (One, One Pro, 1S). The node type registers itself
 * through DEFINE_NODE's static initializer; FORCE_LINK_CALL keeps the linker from dropping it.
 */

#include "Plugins/PolyphasePluginAPI.h"
#include "Plugins/PolyphaseEngineAPI.h"

#include "Tracking/XrealLink.h"
#include "Control/XrealControl.h"
#include "Camera/XrealCamera.h"
#include "Camera/XrealColorCamera.h"
#include "Camera/XrealCameraTexture.h"
#include "Nodes/XrealHead3D.h"

#if LUA_ENABLED
#include "Lua/Xreal_Lua.h"
#endif

#include "Engine.h"  // for FORCE_LINK_CALL

static PolyphaseEngineAPI* sEngineAPI = nullptr;

static int OnLoad(PolyphaseEngineAPI* api)
{
    sEngineAPI = api;

    FORCE_LINK_CALL(XrealHead3D);

    if (api != nullptr && api->LogDebug != nullptr)
    {
        api->LogDebug("XREAL addon loaded");
    }
    return 0;
}

static void OnUnload()
{
    // The background threads run code from this module, so they have to be gone before the
    // editor unloads the module for a hot reload.
    XrealColorCamera::Stop();
    XrealCamera::Stop();
    XrealCameraTexture::Release();
    XrealControl::Shutdown();
    XrealLink::Stop();

    if (sEngineAPI != nullptr && sEngineAPI->LogDebug != nullptr)
    {
        sEngineAPI->LogDebug("XREAL addon unloaded");
    }
    sEngineAPI = nullptr;
}

static void Tick(float /*deltaTime*/)
{
    XrealCameraTexture::Update();
}

static void RegisterTypes(void* /*nodeFactory*/)
{
}

static void RegisterScriptFuncs(lua_State* /*L*/)
{
#if LUA_ENABLED
    XrealHead3D_Lua::Bind();
    Xreal_Lua::Bind();
#endif
}

#if EDITOR
static void RegisterEditorUI(EditorUIHooks* /*hooks*/, uint64_t /*hookId*/)
{
}
#endif

static int FillDesc(PolyphasePluginDesc* desc)
{
    desc->apiVersion = OCTAVE_PLUGIN_API_VERSION;
    desc->pluginName = "XREAL";
    desc->pluginVersion = "0.1.0";
    desc->OnLoad = OnLoad;
    desc->OnUnload = OnUnload;
    desc->Tick = Tick;
    desc->RegisterTypes = RegisterTypes;
    desc->RegisterScriptFuncs = RegisterScriptFuncs;
#if EDITOR
    desc->RegisterEditorUI = RegisterEditorUI;
#else
    desc->RegisterEditorUI = nullptr;
#endif
    desc->OnEditorPreInit = nullptr;
    desc->OnEditorReady = nullptr;
    return 0;
}

#if EDITOR
extern "C" OCTAVE_PLUGIN_API int PolyphasePlugin_GetDesc(PolyphasePluginDesc* desc)
{
    return FillDesc(desc);
}
#else
extern "C" int PolyphasePlugin_GetDesc_com_polyphase_xr_xreal(PolyphasePluginDesc* desc)
{
    return FillDesc(desc);
}
#endif
