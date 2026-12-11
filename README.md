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
result; incompatible signatures could corrupt memory or crash. That is a
contract violation, not something a normal MSVC compiler change does on its
own. Changing an interface layout requires a new IID.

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
