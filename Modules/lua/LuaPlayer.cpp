#include "LuaPlayer.h"

extern "C"
{
#include <lauxlib.h>
#include <lualib.h>
#include <lua.h>
}

#include <stdio.h>
#include <string>

using namespace mutalisk;
using namespace mutalisk::lua;

// ------------------------------------------------------------------
std::string mutalisk::lua::getError(::lua_State *L)
{
    int top = lua_gettop(L);
    if (lua_type(L, top) == LUA_TSTRING)
    {
        return lua_tostring(L, -1);
    }
    else
    {
        return std::string("Error message not available");
    }
}

// ------------------------------------------------------------------
// "include" for the scripts: a path relative to the script that includes it
class CLuaPathTrack
{
  public:
    static char const *funcName;

    static void reset(std::string const &str)
    {
        mLuaCurrentPath = getDirPart(str);
    }

    static void registerFunc(lua_State *L)
    {
        lua_register(L, funcName, &myDoFile);
    }

    static std::string getDirPart(std::string const &str)
    {
        size_t n = str.find_last_of("/\\");
        if (n == std::string::npos)
        {
            return "";
        }
        else
        {
            return str.substr(0, n + 1);
        }
    }

  protected:
    static int myDoFile(lua_State *L)
    {
        const char *fname = luaL_optstring(L, 1, NULL);

        std::string prev = mLuaCurrentPath;
        std::string curName = mLuaCurrentPath + fname;

        mLuaCurrentPath += getDirPart(fname);

        int status = luaL_loadfile(L, curName.c_str());

        if (status != 0)
        {
            lua_error(L);
        }

        lua_call(L, 0, LUA_MULTRET);
        int result = lua_gettop(L) - 1;

        mLuaCurrentPath = prev;

        return result;
    }

  private:
    static std::string mLuaCurrentPath;
};

char const *CLuaPathTrack::funcName = "include";
std::string CLuaPathTrack::mLuaCurrentPath;

// ------------------------------------------------------------------

namespace
{
int myPanic(lua_State *L)
{
    (void)L;
    return 0;
}

  // the scripts only describe data, so they get no access to files or the system
lua_State *createState()
{
    lua_State *L = luaL_newstate();
    luaL_openselectedlibs(L, LUA_GLIBK | LUA_STRLIBK | LUA_TABLIBK | LUA_MATHLIBK, 0);
    CLuaPathTrack::registerFunc(L);
    lua_atpanic(L, myPanic);
    return L;
}
} // namespace

LuaPlayer::LuaPlayer() : L(createState())
{
}

LuaPlayer::~LuaPlayer()
{
    lua_close(L);
}

void LuaPlayer::exec(std::string const &luaNamePath)
{
    std::string filePath;

    if (!luaNamePath.empty() && luaNamePath[0] != '!')
    {
        CLuaPathTrack::reset(mPrefix + CLuaPathTrack::getDirPart(luaNamePath));
        filePath = mPrefix + luaNamePath;
    }
    else
    {
        CLuaPathTrack::reset(CLuaPathTrack::getDirPart(luaNamePath.substr(1)));
        filePath = luaNamePath.substr(1);
    }

    int status = luaL_loadfile(L, filePath.c_str());
    char const *stage = "parsing";
    if (status == 0)
    {
        status = lua_pcall(L, 0, LUA_MULTRET, 0);
        stage = "executing";
    }
    if (status != 0)
    {
        mLastError = getError(L) + ", while " + stage + " " + luaNamePath;
        printf("ERROR: %s\n", mLastError.c_str());
        THROW_LUAERROR(status, mLastError);
    }
}

void LuaPlayer::checkFunction(std::string const &funcName)
{
    int status = 0;
    lua_getglobal(L, funcName.c_str());

    int top = lua_gettop(L);
    if (lua_isnil(L, top))
    {
        THROW_LUAERROR(status, std::string("Function '") + funcName + "' not found");
    }
}

int LuaPlayer::luaErrorHandler() const
{
    lua_getglobal(L, "debug");
    lua_getfield(L, -1, "traceback");
    return lua_gettop(L);
}

void LuaPlayer::garbageCollect()
{
    lua_close(L);
    L = createState();
}

void LuaPlayer::onError(std::string const &luaError)
{
    LuaPlayer::getInstance().mLastError = luaError;
}

LuaPlayer *LuaPlayer::createInstance()
{
  // HACK: work-around for static initialization bug in Release
    static LuaPlayer *dualProtectedInstance = 0;
    if (!dualProtectedInstance)
    {
        dualProtectedInstance = new LuaPlayer();
    }
    return dualProtectedInstance;
}

void LuaPlayer::deleteInstance(LuaPlayer &c)
{
    delete &c;
}

LuaPlayer &LuaPlayer::getInstance()
{
    static LuaPlayer *luaPlayer = LuaPlayer::createInstance();
    return *luaPlayer;
}
