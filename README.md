# Native COM byte-buffer contract sample

This is an original, synthetic sample, not a production incident or a report of
an MSVC defect. It follows the Windows COM in-process server pattern: an
`IClassFactory` creates an `IUnknown`-derived object that the caller uses through
a MIDL-generated vtable. Its byte-buffer operations are inspired by Windows
[`ISequentialStream`](https://learn.microsoft.com/windows/win32/api/objidl/nn-objidl-isequentialstream)
and [`IStream`](https://learn.microsoft.com/windows/win32/api/objidl/nn-objidl-istream);
this is not an implementation or modification of either Windows interface.

The repository contains only one matching contract. There is no alternate IDL,
conditional method insertion, replacement server, or mismatched-build mode.
The checked-in caller and callee work together.

## Caller and callee

| Component | Independent CMake project | Binary |
|---|---|---|
| Caller | `caller` | `caller.exe` |
| Callee | `callee` | `buffer.dll` |

Both projects run MIDL on `contract\ByteBuffer.idl` into their own build
directory. They do not share generated headers or link against each other.
Each can be built with its own MSVC developer environment and build directory.
Use matching architecture and a redistributable at least as recent as the
newest toolset used by either component.

The caller loads the DLL from the full path supplied on its command line,
obtains its standard `DllGetClassObject` export, requests `IClassFactory`,
and creates `IByteBuffer` using the IID generated from the IDL.
All calls run on the caller's initialized STA thread. There is no registry
registration, proxy/stub, cross-apartment call, or cross-process marshaling.
The DLL remains loaded until all interface pointers have been released.

## Contract

`IByteBuffer` has IID `39D594BC-7BC8-49F2-9188-E6A01B723285`.
Counting from zero, its vtable is:

| Slot | Method |
|---|---|
| 0 | `QueryInterface` |
| 1 | `AddRef` |
| 2 | `Release` |
| 3 | `Read` |
| 4 | `Write` |
| 5 | `GetSize` |

`caller\main.c` writes bytes, calls `buffer->lpVtbl->GetSize(buffer, &size)`,
and reads the bytes back. A compile-time assertion checks that the generated
`GetSize` entry is at slot 5. This is ordinary typed vtable dispatch: no
hand-authored replacement vtable or unchecked method pointer is needed.
The caller checks the returned size and content, and exits nonzero on failure.

For COM, an IID identifies a specific immutable layout. The loader, linker,
and `QueryInterface` do not negotiate method order: an existing binary uses
the slot offsets compiled from its header. A server exposing a different
method at slot 5 under this same IID would therefore dispatch the caller's
`GetSize` call to that other method. Compatible signatures could yield a wrong
result; incompatible signatures could corrupt memory or crash. Changing an
interface layout requires a new IID. See the hypothetical scenario below.

## Hypothetical scenario (not in this repository)

This section is a thought experiment only. Nothing in this repository is
upgraded, and no alternate IDL, callee, or build exists here.

Suppose a future MSVC toolset release came with a callee change that inserted
a method into the middle of `IByteBuffer` while keeping the same IID. For
example, the callee's copy of the IDL might become:

```idl
[ object, local, uuid(39D594BC-7BC8-49F2-9188-E6A01B723285), pointer_default(unique) ]
interface IByteBuffer : IUnknown
{
    HRESULT Read(...);
    HRESULT Write(...);
    HRESULT Clear();                     // inserted mid-interface
    HRESULT GetSize([out] ULONG *size);  // moved from slot 5 to slot 6
};
```

Suppose only the callee (`buffer.dll`) were rebuilt with that toolset and IDL.
The caller (`caller.exe`) would still be built from the current toolset and the
current IDL. The two vtables would then disagree:

| Slot | Caller expects (current IDL) | Callee provides (hypothetical IDL) |
|---|---|---|
| 0-2 | `IUnknown` | `IUnknown` |
| 3 | `Read` | `Read` |
| 4 | `Write` | `Write` |
| 5 | `GetSize(ULONG*)` | `Clear()` |
| 6 | (none) | `GetSize(ULONG*)` |

### What would happen at runtime

1. `DllGetClassObject`, `CreateInstance`, and `QueryInterface(IID_IByteBuffer)`
   all succeed, because the IID did not change.
2. `Write` (slot 4) still works.
3. The caller's `buffer->lpVtbl->GetSize(buffer, &size)` is compiled as "call
   the function pointer at slot 5". In the callee that slot is `Clear`, so the
   buffer is erased, `S_OK` is returned, and `size` is never written.
4. The caller prints `GetSize (vtable slot 5): 0; expected: 16` and reports a
   failure. There is no crash. This is silent wrong behaviour: the data was
   destroyed by a call that was meant to be read-only.

If the inserted method had a signature that did not match the slot (for
example one that writes through a pointer argument the caller never passed),
the same mismatch could corrupt memory or crash instead.

### Why nothing would fail at build time

- Each project runs MIDL on its own copy of the IDL and compiles on its own.
  Neither one sees the other's generated header.
- COM vtable calls are indirect calls through a function-pointer table. The
  caller imports no symbol for `GetSize`, so the linker has nothing to check.
- The only runtime identity check is the IID, and that stays the same.
- The caller's `C_ASSERT` checks the caller's own generated header, which still
  puts `GetSize` at slot 5.

COM's own rule (an IID names an immutable layout, so a changed interface needs
a new IID such as `IByteBuffer2`) exists to prevent exactly this mismatch.

## Build and run

Install Visual Studio C++ build tools, a Windows SDK with MIDL, CMake, and
Ninja. From an x64 MSVC developer command prompt in the repository root:

```bat
cmake -S callee -B build\callee -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build\callee
cmake -S caller -B build\caller -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build\caller
build\caller\caller.exe "%CD%\build\callee\buffer.dll"
```

Expected output:

```text
GetSize (vtable slot 5): 16; expected: 16
PASS: wrote, measured, and read the same data through COM.
```

For Release, use separate build directories and `-DCMAKE_BUILD_TYPE=Release`.
Building just one project does not build or replace the other binary.
The server stores up to 4096 bytes; reads and writes are bounds-checked.
