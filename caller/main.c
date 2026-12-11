#define COBJMACROS
#include <windows.h>
#include <objbase.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ByteBuffer.h"
#include "../contract/ClassId.h"

typedef HRESULT (STDAPICALLTYPE *GetClassObject)(REFCLSID, REFIID, void**);

/* IUnknown occupies slots 0-2; Read, Write, GetSize occupy slots 3-5. */
C_ASSERT(offsetof(IByteBufferVtbl, GetSize) ==
         5 * sizeof(((IByteBufferVtbl*)0)->QueryInterface));

int wmain(int argc, wchar_t** argv)
{
    HMODULE module = NULL;
    IClassFactory* factory = NULL;
    IByteBuffer* buffer = NULL;
    GetClassObject get_class_object;
    const BYTE payload[] = "COM buffer data";
    BYTE contents[sizeof(payload)] = {0};
    ULONG written = 0, size = 0, read = 0;
    HRESULT hr;
    int result = 1;

    if (argc != 2) {
        fwprintf(stderr, L"usage: caller.exe <full path to buffer.dll>\n");
        return 1;
    }
    hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(hr)) {
        fprintf(stderr, "CoInitializeEx failed: 0x%08lX\n", (ULONG)hr);
        return 1;
    }
    module = LoadLibraryExW(argv[1], NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!module) {
        fprintf(stderr, "LoadLibraryExW failed: %lu\n", GetLastError());
        goto cleanup;
    }
    get_class_object = (GetClassObject)GetProcAddress(module, "DllGetClassObject");
    if (!get_class_object) {
        fprintf(stderr, "GetProcAddress failed: %lu\n", GetLastError());
        goto cleanup;
    }
    hr = get_class_object(&CLSID_ByteBuffer, &IID_IClassFactory, (void**)&factory);
    if (FAILED(hr)) {
        fprintf(stderr, "DllGetClassObject failed: 0x%08lX\n", (ULONG)hr);
        goto cleanup;
    }
    hr = IClassFactory_CreateInstance(factory, NULL, &IID_IByteBuffer, (void**)&buffer);
    if (FAILED(hr)) {
        fprintf(stderr, "CreateInstance failed: 0x%08lX\n", (ULONG)hr);
        goto cleanup;
    }
    hr = buffer->lpVtbl->Write(buffer, 0, sizeof(payload), payload, &written);
    if (FAILED(hr) || written != sizeof(payload)) {
        fprintf(stderr, "Write failed: hr=0x%08lX, written=%lu\n", (ULONG)hr, written);
        goto cleanup;
    }
    hr = buffer->lpVtbl->GetSize(buffer, &size);
    printf("GetSize (vtable slot 5): %lu; expected: %lu\n",
           size, (ULONG)sizeof(payload));
    if (FAILED(hr) || size != sizeof(payload)) {
        fprintf(stderr, "GetSize failed: hr=0x%08lX, size=%lu\n", (ULONG)hr, size);
        goto cleanup;
    }
    hr = buffer->lpVtbl->Read(buffer, 0, sizeof(contents), contents, &read);
    if (FAILED(hr) || read != sizeof(payload) ||
        memcmp(contents, payload, sizeof(payload)) != 0) {
        fprintf(stderr, "Read failed: hr=0x%08lX, read=%lu\n", (ULONG)hr, read);
        goto cleanup;
    }
    puts("PASS: wrote, measured, and read the same data through COM.");
    result = 0;

cleanup:
    if (buffer) {
        IByteBuffer_Release(buffer);
    }
    if (factory) {
        IClassFactory_Release(factory);
    }
    if (module) {
        FreeLibrary(module);
    }
    CoUninitialize();
    return result;
}
