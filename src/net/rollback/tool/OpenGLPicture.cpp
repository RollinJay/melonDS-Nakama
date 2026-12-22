/*
    Copyright 2016-2026 melonDS team

    This file is part of melonDS.

    melonDS is free software: you can redistribute it and/or modify it under
    the terms of the GNU General Public License as published by the Free
    Software Foundation, either version 3 of the License, or (at your option)
    any later version.

    melonDS is distributed in the hope that it will be useful, but WITHOUT ANY
    WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
    FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along
    with melonDS. If not, see http://www.gnu.org/licenses/.
*/

// The OpenGL picture of a session's shown console (GPU::SetMirror), without a window.

#include <cstdio>

#include "ToolCommon.h"

#ifdef NETPLAY_TOOL_OPENGL

#include "frontend/glad/glad_egl.h"
#include "GPU_OpenGL.h"
#include "NDS.h"
#include "plugins/PluginManager.h"

using namespace melonDS;
using namespace melonDS::RollbackNet;

namespace NetplayTool
{

typedef EGLDisplay (EGLAPIENTRYP GetPlatformDisplayFn)(EGLenum platform, void* display, const intptr_t* attribs);

static bool StartContext()
{
    static int state = 0;
    if (state) return state > 0;
    state = -1;

    if (!gladLoadEGL()) return false;
    auto getDisplay = (GetPlatformDisplayFn)eglGetProcAddress("eglGetPlatformDisplay");
    if (!getDisplay) return false;
    const EGLenum kSurfaceless = 0x31DD; // EGL_PLATFORM_SURFACELESS_MESA
    EGLDisplay display = getDisplay(kSurfaceless, (void*)EGL_DEFAULT_DISPLAY, nullptr);
    if (display == EGL_NO_DISPLAY || !eglInitialize(display, nullptr, nullptr)) return false;
    if (!eglBindAPI(EGL_OPENGL_API)) return false;

    const EGLint configattr[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_SURFACE_TYPE, 0, EGL_NONE};
    EGLConfig config;
    EGLint count = 0;
    if (!eglChooseConfig(display, configattr, &config, 1, &count) || count < 1) return false;

    const EGLint ctxattr[] = {EGL_CONTEXT_MAJOR_VERSION, 4, EGL_CONTEXT_MINOR_VERSION, 3,
                              EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE};
    EGLContext ctx = eglCreateContext(display, config, EGL_NO_CONTEXT, ctxattr);
    if (ctx == EGL_NO_CONTEXT || !eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) return false;
    if (!gladLoadGLLoader((GLADloadproc)eglGetProcAddress)) return false;

    printf("OpenGL: %s\n", (const char*)glGetString(GL_RENDERER));
    state = 1;
    return true;
}

static Plugins::Plugin* Mix = nullptr;

static void StartMix(NDS& nds, int scale, bool mayWrite)
{
    Mix = Plugins::PluginManager::load(nds.GetNDSCart()->GetHeader().GameCodeAsU32());
    Mix->setOnline(!mayWrite, &nds);
    Mix->loadConfigs([](std::string) { return false; }, [](std::string) { return 0; },
                     [](std::string) { return std::string(); });
    Mix->setInternalResolutionScale(scale);
    printf("mix: %s\n", Mix->isStock() ? "this game has none" : "on");
}

void RunShownFrame(NetplayMachine& machine, const PlayerInput* inputs)
{
    if (!Mix || !machine.Console(machine.LocalConsole())->GPU.GetMirror())
    {
        machine.RunFrame(inputs);
        return;
    }
    // as EmuThread::netplayStep() does (wide, so that the mix wants to change the game's camera)
    Mix->refreshGameScene();
    machine.RunFrame(inputs);
    Mix->buildShapes();
    Mix->setAspectRatio(16.f / 9.f);
}

bool StartOpenGLPicture(const Options& opt, NDS& nds)
{
    const int scale = opt.OpenGL;
    const bool compute = opt.OpenGLCompute;
    if (!StartContext())
    {
        fprintf(stderr, "no OpenGL here\n");
        return false;
    }
    if (opt.Mix)
        StartMix(nds, scale, opt.MixWrites);
    if (!nds.GPU.SetMirror(std::make_unique<GLRenderer>(nds, Mix, compute)))
    {
        fprintf(stderr, "the OpenGL renderer did not start\n");
        return false;
    }
    RendererSettings rs {};
    rs.ScaleFactor = scale;
    nds.GPU.GetMirror()->SetRenderSettings(rs);
    int current, total;
    while (nds.GPU.GetMirror()->NeedsShaderCompile())
        nds.GPU.GetMirror()->ShaderCompileStep(current, total);
    return true;
}

bool ReadOpenGLPicture(NDS& nds, int scale, std::vector<u8>& rgb)
{
    void* tex = nullptr;
    void* none = nullptr;
    if (!nds.GPU.GetMirror()) return false;
    nds.GPU.GetMirror()->GetFramebuffers(&tex, &none);

    // the two screens, the top one first
    std::vector<u8> rgba((size_t)256 * 192 * 2 * scale * scale * 4);
    glBindTexture(GL_TEXTURE_2D_ARRAY, *(GLuint*)tex);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glGetTexImage(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) fprintf(stderr, "OpenGL error %04X\n", err);

    rgb.resize(rgba.size() / 4 * 3);
    for (size_t i = 0; i < rgba.size() / 4; i++)
    {
        rgb[i * 3 + 0] = rgba[i * 4 + 0];
        rgb[i * 3 + 1] = rgba[i * 4 + 1];
        rgb[i * 3 + 2] = rgba[i * 4 + 2];
    }
    return true;
}

}

#else

namespace NetplayTool
{

void RunShownFrame(melonDS::RollbackNet::NetplayMachine& machine, const melonDS::RollbackNet::PlayerInput* inputs)
{
    machine.RunFrame(inputs);
}

bool StartOpenGLPicture(const Options& opt, melonDS::NDS& nds)
{
    fprintf(stderr, "this build of the tool has no OpenGL\n");
    return false;
}

bool ReadOpenGLPicture(melonDS::NDS& nds, int scale, std::vector<melonDS::u8>& rgb)
{
    return false;
}

}

#endif
