// GBFan.cpp - MSI Afterburner monitoring plugin for GIGABYTE laptops.
// License: MIT (see LICENSE)
// Exposes 4 data sources read through the GB_WMIACPI_Get WMI class (root\wmi):
//   GB CPU temperature, GB GPU temperature, GB CPU fan, GB GPU fan
// Build as Win32 (x86) DLL, put into <Afterburner>\Plugins\Monitoring\
#define WIN32_LEAN_AND_MEAN
#define _WIN32_DCOM
#include <windows.h>
#include <objbase.h>
#include <wbemidl.h>
#include <float.h>
#include <string.h>

#include "MAHMSharedMemory.h"
#include "MSIAfterburnerMonitoringSourceDesc.h"

#pragma comment(lib, "wbemuuid.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

#define GB_API extern "C" __declspec(dllexport)

#define SOURCES_NUM      4
#define POLL_PERIOD_MS   2000

struct SOURCE_INFO
{
    const char* name;
    const char* units;
    const char* format;
    DWORD       id;
    float       minLimit;
    float       maxLimit;
    const wchar_t* method;   // WMI method name
    const char* group;       // OSD group (one OSD line per group)
};

static const SOURCE_INFO g_info[SOURCES_NUM] =
{
    { "GB CPU temperature", "\xB0" "C", "%.0f", MONITORING_SOURCE_ID_PLUGIN_CPU,  0.0f,  110.0f,  L"getCpuTemp",  "GB CPU" },
    { "GB GPU temperature", "\xB0" "C", "%.0f", MONITORING_SOURCE_ID_PLUGIN_GPU,  0.0f,  110.0f,  L"getGpuTemp1", "GB GPU" },
    { "GB CPU fan",         "RPM",      "%.0f", MONITORING_SOURCE_ID_PLUGIN_CPU,  0.0f, 7000.0f,  L"getRpm1",     "GB CPU" },
    { "GB GPU fan",         "RPM",      "%.0f", MONITORING_SOURCE_ID_PLUGIN_GPU,  0.0f, 7000.0f,  L"getRpm2",     "GB GPU" },
};

static volatile float g_values[SOURCES_NUM] = { FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX };
static volatile LONG  g_started = 0;
static volatile LONG  g_stop    = 0;

//////////////////////////////////////////////////////////////////////
// WMI helpers
//////////////////////////////////////////////////////////////////////
static void Blanket(IUnknown* p)
{
    CoSetProxyBlanket(p, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, NULL,
        RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE);
}

static bool Connect(IWbemServices** ppSvc, BSTR* pPath)
{
    IWbemLocator* loc = NULL;
    if (FAILED(CoCreateInstance(CLSID_WbemLocator, 0, CLSCTX_INPROC_SERVER,
                                IID_IWbemLocator, (LPVOID*)&loc)))
        return false;

    BSTR ns = SysAllocString(L"ROOT\\WMI");
    IWbemServices* svc = NULL;
    HRESULT hr = loc->ConnectServer(ns, NULL, NULL, NULL, 0, NULL, NULL, &svc);
    SysFreeString(ns);
    loc->Release();
    if (FAILED(hr) || !svc)
        return false;

    Blanket(svc);

    BSTR cls = SysAllocString(L"GB_WMIACPI_Get");
    IEnumWbemClassObject* en = NULL;
    hr = svc->CreateInstanceEnum(cls, WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, NULL, &en);
    SysFreeString(cls);
    if (FAILED(hr) || !en)
    {
        svc->Release();
        return false;
    }
    Blanket(en);

    IWbemClassObject* obj = NULL;
    ULONG ret = 0;
    hr = en->Next(10000, 1, &obj, &ret);
    en->Release();
    if (FAILED(hr) || ret == 0 || !obj)
    {
        svc->Release();
        return false;
    }

    BSTR path = NULL;
    VARIANT v; VariantInit(&v);
    if (SUCCEEDED(obj->Get(L"__PATH", 0, &v, NULL, NULL)) && v.vt == VT_BSTR && v.bstrVal)
        path = SysAllocString(v.bstrVal);
    VariantClear(&v);
    obj->Release();

    if (!path)
    {
        svc->Release();
        return false;
    }

    *ppSvc  = svc;
    *pPath  = path;
    return true;
}

// returns value or FLT_MAX on error
static float CallMethod(IWbemServices* svc, BSTR path, const wchar_t* method)
{
    float result = FLT_MAX;

    BSTR m = SysAllocString(method);
    IWbemClassObject* out = NULL;
    HRESULT hr = svc->ExecMethod(path, m, 0, NULL, NULL, &out, NULL);
    SysFreeString(m);

    if (SUCCEEDED(hr) && out)
    {
        VARIANT v; VariantInit(&v);
        if (SUCCEEDED(out->Get(L"Data", 0, &v, NULL, NULL)))
        {
            if (SUCCEEDED(VariantChangeType(&v, &v, 0, VT_I4)))
            {
                if (v.lVal >= 0)            // negative = error, same as in FanMonitor.cs
                    result = (float)v.lVal;
            }
        }
        VariantClear(&v);
        out->Release();
    }
    return result;
}

//////////////////////////////////////////////////////////////////////
// Worker thread: polls WMI every 2 s and caches values.
// Afterburner only reads the cache, so its monitoring thread never blocks.
//////////////////////////////////////////////////////////////////////
static DWORD WINAPI Worker(LPVOID)
{
    if (FAILED(CoInitializeEx(NULL, COINIT_MULTITHREADED)))
        return 0;

    // may fail with RPC_E_TOO_LATE if host already set security - that's fine
    CoInitializeSecurity(NULL, -1, NULL, NULL, RPC_C_AUTHN_LEVEL_DEFAULT,
                         RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE, NULL);

    IWbemServices* svc = NULL;
    BSTR path = NULL;

    while (!g_stop)
    {
        if (!svc)
            Connect(&svc, &path);

        if (svc)
        {
            int okCount = 0;
            for (int i = 0; i < SOURCES_NUM; i++)
            {
                float v = CallMethod(svc, path, g_info[i].method);
                g_values[i] = v;
                if (v != FLT_MAX) okCount++;
            }

            if (okCount == 0)
                // connection is probably broken, reconnect on the next cycle
            {
                SysFreeString(path); path = NULL;
                svc->Release();      svc  = NULL;
            }
        }

        for (int t = 0; t < POLL_PERIOD_MS && !g_stop; t += 100)
            Sleep(100);
    }

    if (path) SysFreeString(path);
    if (svc)  svc->Release();
    CoUninitialize();
    return 0;
}

static void EnsureStarted()
{
    if (InterlockedCompareExchange(&g_started, 1, 0) == 0)
    {
        // pin the DLL in memory: the host may call FreeLibrary on plugins,
        // and our worker thread must never outlive its code
        HMODULE hPin = NULL;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                           (LPCSTR)&EnsureStarted, &hPin);

        HANDLE h = CreateThread(NULL, 0, Worker, NULL, 0, NULL);
        if (h)
            CloseHandle(h);
    }
}

//////////////////////////////////////////////////////////////////////
// DLL entry point
//////////////////////////////////////////////////////////////////////
extern "C" BOOL APIENTRY DllMain(HINSTANCE hInst, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(hInst);
    else if (reason == DLL_PROCESS_DETACH)
        g_stop = 1;
    return TRUE;
}

//////////////////////////////////////////////////////////////////////
// Exports called by MSI Afterburner
//////////////////////////////////////////////////////////////////////
GB_API BOOL SetupSource(DWORD /*dwIndex*/, HWND /*hWnd*/)
{
    return FALSE;   // no additional settings
}

GB_API DWORD GetSourcesNum()
{
    EnsureStarted();
    return SOURCES_NUM;
}

GB_API BOOL GetSourceDesc(DWORD dwIndex, LPMONITORING_SOURCE_DESC pDesc)
{
    if (!pDesc || dwIndex >= SOURCES_NUM)
        return FALSE;

    const SOURCE_INFO& s = g_info[dwIndex];

    // note: dwVersion is filled by the host, do not touch it
    strcpy_s(pDesc->szName,   sizeof(pDesc->szName),   s.name);
    strcpy_s(pDesc->szUnits,  sizeof(pDesc->szUnits),  s.units);
    strcpy_s(pDesc->szFormat, sizeof(pDesc->szFormat), s.format);
    strcpy_s(pDesc->szGroup,  sizeof(pDesc->szGroup),  s.group);

    pDesc->dwID         = s.id;
    pDesc->dwInstance   = 0xFFFFFFFF;       // single instance, no %d templates
    pDesc->fltMaxLimit  = s.maxLimit;
    pDesc->fltMinLimit  = s.minLimit;

    pDesc->szNameTemplate[0]  = 0;
    pDesc->szGroupTemplate[0] = 0;

    return TRUE;
}

GB_API FLOAT GetSourceData(DWORD dwIndex)
{
    if (dwIndex >= SOURCES_NUM)
        return FLT_MAX;

    return g_values[dwIndex];   // FLT_MAX = data not available
}
