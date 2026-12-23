#pragma once
#include <cstddef>
#include <cstring>
#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

// Pone un archivo MIDI en el portapapeles de Windows.
inline bool copyMidiToClipboard (void* window, const void* data, size_t size)
{
#if defined(_WIN32)
    const UINT format = RegisterClipboardFormatW (L"Standard MIDI File");
    HGLOBAL mem = GlobalAlloc (GMEM_MOVEABLE, size);
    if (format == 0 || mem == nullptr) return false;
    void* dest = GlobalLock (mem);
    if (dest == nullptr) { GlobalFree (mem); return false; }
    std::memcpy (dest, data, size);
    GlobalUnlock (mem);
    if (! OpenClipboard (static_cast<HWND> (window))) { GlobalFree (mem); return false; }
    EmptyClipboard();
    const bool ok = SetClipboardData (format, mem) != nullptr;
    CloseClipboard();
    if (! ok) GlobalFree (mem);
    return ok;
#else
    (void) window; (void) data; (void) size;
    return false;
#endif
}
