#include <windows.h>
#include <wrl.h>
#include <array>
#include <cstring>

#include "ByteBuffer.h"
#include "../contract/ClassId.h"

using Microsoft::WRL::ClassicCom;
using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Make;
using Microsoft::WRL::RuntimeClass;
using Microsoft::WRL::RuntimeClassFlags;

class ByteBuffer final :
    public RuntimeClass<RuntimeClassFlags<ClassicCom>, IByteBuffer>
{
public:
    HRESULT STDMETHODCALLTYPE Read(
        ULONG offset, ULONG count, BYTE* buffer, ULONG* read) override
    {
        if (!read) {
            return E_POINTER;
        }
        *read = 0;
        if (count && !buffer) {
            return E_POINTER;
        }
        if (offset > size_) {
            return E_INVALIDARG;
        }
        const ULONG available = size_ - offset;
        const ULONG copied = count < available ? count : available;
        if (copied) {
            memcpy_s(buffer, count, data_.data() + offset, copied);
        }
        *read = copied;
        return copied == count ? S_OK : S_FALSE;
    }

    HRESULT STDMETHODCALLTYPE Write(
        ULONG offset, ULONG count, const BYTE* buffer, ULONG* written) override
    {
        if (!written) {
            return E_POINTER;
        }
        *written = 0;
        if (count && !buffer) {
            return E_POINTER;
        }
        if (offset > data_.size() || count > data_.size() - offset) {
            return STG_E_MEDIUMFULL;
        }
        if (count) {
            memcpy_s(data_.data() + offset, data_.size() - offset, buffer, count);
            if (offset + count > size_) {
                size_ = offset + count;
            }
        }
        *written = count;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetSize(ULONG* size) override
    {
        if (!size) {
            return E_POINTER;
        }
        *size = size_;
        return S_OK;
    }

private:
    std::array<BYTE, 4096> data_{};
    ULONG size_ = 0;
};

class BufferFactory final :
    public RuntimeClass<RuntimeClassFlags<ClassicCom>, IClassFactory>
{
public:
    HRESULT STDMETHODCALLTYPE CreateInstance(
        IUnknown* outer, REFIID iid, void** object) override
    {
        if (!object) {
            return E_POINTER;
        }
        *object = nullptr;
        if (outer) {
            return CLASS_E_NOAGGREGATION;
        }
        auto buffer = Make<ByteBuffer>();
        return buffer ? buffer->QueryInterface(iid, object) : E_OUTOFMEMORY;
    }

    HRESULT STDMETHODCALLTYPE LockServer(BOOL) override
    {
        // The caller owns the module handle for this registration-free sample.
        return E_NOTIMPL;
    }
};

extern "C" HRESULT __stdcall DllGetClassObject(
    REFCLSID clsid, REFIID iid, void** object)
{
    if (!object) {
        return E_POINTER;
    }
    *object = nullptr;
    if (clsid != CLSID_ByteBuffer) {
        return CLASS_E_CLASSNOTAVAILABLE;
    }
    auto factory = Make<BufferFactory>();
    return factory ? factory->QueryInterface(iid, object) : E_OUTOFMEMORY;
}
