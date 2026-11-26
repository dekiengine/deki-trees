// Package entry point for deki-trees.
#include "DekiTreesAPI.h"
#include <deki/interop/Plugin.h>

extern void DekiTreesRegisterComponents();
extern int DekiTreesGetAutoComponentCount();
extern const Deki::ComponentMeta* DekiTreesGetAutoComponentMeta(int index);

#ifdef DEKI_EDITOR

static bool s_TreesRegistered = false;

extern "C"
{
    DEKI_TREES_API int DekiTreesEnsureRegistered(void)
    {
        if (s_TreesRegistered)
        {
            return ::DekiTreesGetAutoComponentCount();
        }
        s_TreesRegistered = true;
        ::DekiTreesRegisterComponents();
        return ::DekiTreesGetAutoComponentCount();
    }

    DEKI_PLUGIN_API const char* DekiPluginGetName(void)
    {
        return "Deki Trees Package";
    }
    DEKI_PLUGIN_API const char* DekiPluginGetVersion(void)
    {
#ifdef DEKI_PACKAGE_VERSION
        return DEKI_PACKAGE_VERSION;
#else
        return "0.0.0-dev";
#endif
    }
    DEKI_PLUGIN_API int DekiPluginInit(void)
    {
        return 0;
    }
    DEKI_PLUGIN_API void DekiPluginShutdown(void)
    {
        s_TreesRegistered = false;
    }
    DEKI_PLUGIN_API int DekiPluginGetComponentCount(void)
    {
        return ::DekiTreesGetAutoComponentCount();
    }
    DEKI_PLUGIN_API const Deki::ComponentMeta* DekiPluginGetComponentMeta(int index)
    {
        return ::DekiTreesGetAutoComponentMeta(index);
    }
    DEKI_PLUGIN_API void DekiPluginRegisterComponents(void)
    {
        DekiTreesEnsureRegistered();
    }
}  // extern "C"

#endif  // DEKI_EDITOR
