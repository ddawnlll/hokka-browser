// ============================================================================
// src/operating_systems/win32/image_win.cpp — Windows WIC image decoder for M1c <img> rendering
// ============================================================================
//
// WHY
//   Windows ships WIC (PNG/JPEG/GIF/TIFF/BMP/WebP via codecs), so no
//   third-party image library is needed [M:Y4]. Decode is split into a
//   stateless decode_rgba (any worker thread) and adopt (engine thread),
//   mirroring the macOS ImageIO path, so nothing re-enters Goose [M:Y8].
//
// WHAT
//   Probes intrinsic dimensions, decodes through a WIC scaler at the display
//   target, and stores tightly packed RGBA8 buffers in a fixed 128-slot table,
//   with a shared atomic 64 MiB reservation budget and explicit release via
//   hokka_image_clear_all() [M:I1] [M:I6].
//
// WHERE
//   Windows host / worker threads ──decode──▶ hokka_image_decode_rgba
//   engine thread ──adopt/pixels/clear──▶ this file
//   Renderer ──reads pixels──▶ hokka_image_pixels
//
// INVARIANTS
//   - Caps decoded image dimensions at 4096x4096 to prevent OOM bombs.
//   - Pure leaf code; never calls back into Goose [M:Y8].
//   - Table state (g_images/count/total) is touched on the engine thread only;
//     only g_image_reserved_bytes is shared across threads.
//
// MONOGRAPH   [M:I1] [M:I6] [M:Y8] [M:M1c]
// ============================================================================

#include "engine/images/decoder.h"

#include <atomic>
#include <cstdlib>

#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

#define HOKKA_MAX_IMAGES 128
#define HOKKA_MAX_IMG_DIM 4096
#define HOKKA_MAX_IMG_TOTAL_BYTES (size_t(64) * 1024u * 1024u)

namespace {

struct DecodedImage {
    uint8_t *rgba;
    uint32_t w;
    uint32_t h;
    uint64_t generation;
};

DecodedImage g_images[HOKKA_MAX_IMAGES];
uint32_t g_image_count = 0;
uint64_t g_image_next_generation = 1;
size_t g_image_total_bytes = 0;
// Shared across decode workers: reservations plus atomic ledger counters.
std::atomic<size_t> g_image_reserved_bytes{0};
std::atomic<uint64_t> g_image_resident_bytes{0};
std::atomic<uint64_t> g_image_resident_peak_bytes{0};
std::atomic<uint32_t> g_image_resident_count{0};
std::atomic<uint32_t> g_image_count_published{0};
std::atomic<uint64_t> g_image_inflight_bytes{0};
std::atomic<uint64_t> g_image_inflight_peak_bytes{0};
std::atomic<uint64_t> g_image_owned_peak_bytes{0};
std::atomic<uint64_t> g_image_total_decoded_bytes{0};
std::atomic<uint64_t> g_image_total_encoded_bytes{0};
std::atomic<uint32_t> g_image_decode_count{0};
std::atomic<uint32_t> g_image_decode_failures{0};
std::atomic<uint32_t> g_image_budget_rejections{0};
// Per-worker budget outcome, so one worker's refusal cannot mask another's failure.
thread_local bool tls_budget_rejected = false;

// Raises `peak` to `value` without lowering it.
void raise_peak(std::atomic<uint64_t> &peak, uint64_t value) {
    uint64_t cur = peak.load(std::memory_order_relaxed);
    while (value > cur &&
           !peak.compare_exchange_weak(cur, value, std::memory_order_relaxed)) {
    }
}

// Records one decoded buffer entering the transient (not-yet-adopted) set.
void stats_pending_add(size_t bytes) {
    uint64_t inflight = g_image_inflight_bytes.fetch_add(bytes) + bytes;
    raise_peak(g_image_inflight_peak_bytes, inflight);
    raise_peak(g_image_owned_peak_bytes,
               g_image_resident_bytes.load(std::memory_order_relaxed) + inflight);
}

// Removes one decoded buffer from the transient set.
void stats_pending_sub(size_t bytes) {
    g_image_inflight_bytes.fetch_sub(bytes);
}

// Records a decoded RGBA buffer becoming resident in the image table.
void stats_adopted(size_t bytes) {
    stats_pending_sub(bytes);
    g_image_total_bytes += bytes;
    uint64_t resident = g_image_resident_bytes.fetch_add(bytes) + bytes;
    raise_peak(g_image_resident_peak_bytes, resident);
    raise_peak(g_image_owned_peak_bytes,
               resident +
               g_image_inflight_bytes.load(std::memory_order_relaxed));
}

// Records a decoder attempt and its outcome.
void stats_encoded(size_t bytes) {
    g_image_total_encoded_bytes.fetch_add(bytes);
}
void stats_decoded(size_t bytes) {
    g_image_total_decoded_bytes.fetch_add(bytes);
    g_image_decode_count.fetch_add(1u);
}
void stats_failed() { g_image_decode_failures.fetch_add(1u); }
void stats_budget_rejected() { g_image_budget_rejections.fetch_add(1u); }

// RAII for CoInitializeEx: only uninitialize when this call initialized COM
// (S_OK/S_FALSE). RPC_E_CHANGED_MODE means the thread is already MTA — WIC
// works there too, so proceed without touching the existing mode.
struct ComApartment {
    bool owns;
    ComApartment() : owns(SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED))) {}
    ~ComApartment() { if (owns) CoUninitialize(); }
};

}  // namespace

extern "C" {

// Returns total decoded RGBA8 bytes currently held in the image table.
size_t hokka_image_total_bytes(void) {
    return size_t(g_image_resident_bytes.load(std::memory_order_relaxed));
}

// Copies the single image ledger snapshot.
void hokka_image_stats(HokkaImageStats *out) {
    if (!out) return;
    out->table_count = g_image_resident_count.load(std::memory_order_relaxed);
    out->table_capacity = HOKKA_MAX_IMAGES;
    out->max_dimension = HOKKA_MAX_IMG_DIM;
    out->decode_count = g_image_decode_count.load();
    out->decode_failures = g_image_decode_failures.load();
    out->budget_rejections = g_image_budget_rejections.load();
    out->resident_bytes = g_image_resident_bytes.load(std::memory_order_relaxed);
    out->resident_peak_bytes = g_image_resident_peak_bytes.load();
    out->inflight_bytes = g_image_inflight_bytes.load();
    out->inflight_peak_bytes = g_image_inflight_peak_bytes.load();
    out->owned_peak_bytes = g_image_owned_peak_bytes.load();
    out->total_decoded_bytes = g_image_total_decoded_bytes.load();
    out->total_encoded_bytes = g_image_total_encoded_bytes.load();
    out->reserved_bytes = g_image_reserved_bytes.load();
    out->budget_bytes = HOKKA_MAX_IMG_TOTAL_BYTES;
    out->encoded_inflight_bytes = 0;
    out->encoded_peak_bytes = 0;
    out->scratch_inflight_bytes = 0;
    out->scratch_peak_bytes = 0;
    out->staging_bytes = 0;
    out->staging_peak_bytes = 0;
    out->freed_bytes = 0;
    out->queue_waits = 0;
    out->uma_unified = 0;
}

void hokka_image_track_encoded(int64_t delta) { (void)delta; }
void hokka_image_track_scratch(int64_t delta) { (void)delta; }
void hokka_image_track_staging(int64_t delta) { (void)delta; }
bool hokka_image_queue_acquire(size_t est_bytes, const volatile int *cancel) {
    (void)est_bytes; return !(cancel && *cancel);
}
void hokka_image_queue_release(size_t est_bytes) { (void)est_bytes; }
const uint8_t *hokka_image_pin_pixels(uint32_t img_id, uint32_t *out_w, uint32_t *out_h,
                                      void **out_token) {
    if (out_token) *out_token = nullptr;
    return hokka_image_pixels(img_id, out_w, out_h);
}
void hokka_image_unpin_pixels(void *token) { (void)token; }
bool hokka_image_release_cpu(uint32_t img_id) { return hokka_image_evict(img_id); }

// Frees a decoded buffer that will never be adopted (navigation cancellation).
void hokka_image_discard(uint8_t *rgba, uint32_t w, uint32_t h) {
    if (!rgba) return;
    stats_pending_sub(size_t(w) * h * 4);
    free(rgba);
}

// Atomically reserves a decoded-image allocation against the shared 64 MiB budget.
bool hokka_image_reserve(size_t bytes) {
    if (bytes > HOKKA_MAX_IMG_TOTAL_BYTES) return false;
    size_t reserved = g_image_reserved_bytes.load(std::memory_order_relaxed);
    while (reserved <= HOKKA_MAX_IMG_TOTAL_BYTES - bytes) {
        if (g_image_reserved_bytes.compare_exchange_weak(
                reserved, reserved + bytes, std::memory_order_relaxed)) {
            return true;
        }
    }
    return false;
}

// Returns a decoded buffer's reservation to the shared budget. 0 is a no-op.
void hokka_image_release_reservation(size_t bytes) {
    if (!bytes) return;
    size_t cur = g_image_reserved_bytes.load(std::memory_order_relaxed);
    while (cur > 0) {
        size_t next = (cur > bytes) ? (cur - bytes) : 0;
        if (g_image_reserved_bytes.compare_exchange_weak(
                cur, next, std::memory_order_relaxed)) {
            break;
        }
    }
}

// Releases all adopted pixel buffers on the engine thread [M:I1].
void hokka_image_clear_all(void) {
    // Only release adopted bytes here. In-flight workers from the previous page
    // still own their reservations and return them via release after clear_all.
    hokka_image_release_reservation(g_image_total_bytes);
    for (uint32_t i = 0; i < g_image_count; i++) {
        free(g_images[i].rgba);
        g_images[i].rgba = NULL;
        g_images[i].w = 0;
        g_images[i].h = 0;
        g_images[i].generation = 0;
    }
    g_image_next_generation += 1;
    g_image_count = 0;
    g_image_total_bytes = 0;
    g_image_count_published.store(0);
    g_image_resident_bytes.store(0);
    g_image_resident_count.store(0);
}

// Returns a read-only pointer to RGBA8 pixels for a 1-based img_id, or NULL.
const uint8_t *hokka_image_pixels(uint32_t img_id, uint32_t *out_w, uint32_t *out_h) {
    if (img_id == 0 || img_id > g_image_count) return NULL;
    const DecodedImage *im = &g_images[img_id - 1];
    if (out_w) *out_w = im->w;
    if (out_h) *out_h = im->h;
    return im->rgba;
}

uint64_t hokka_image_generation(uint32_t img_id) {
    if (img_id == 0 || img_id > g_image_count) return 0;
    const DecodedImage *im = &g_images[img_id - 1];
    return im->rgba ? im->generation : 0;
}

uint64_t hokka_image_table_generation(void) {
    return g_image_next_generation;
}

// Frees one decoded buffer but keeps the slot and its id valid for refill.
bool hokka_image_evict(uint32_t img_id) {
    if (img_id == 0 || img_id > g_image_count) return false;
    DecodedImage *im = &g_images[img_id - 1];
    if (!im->rgba) return false;
    size_t bytes = size_t(im->w) * im->h * 4;
    free(im->rgba);
    im->rgba = NULL;
    im->w = 0;
    im->h = 0;
    im->generation = ++g_image_next_generation;
    g_image_total_bytes -= bytes;
    g_image_resident_bytes.fetch_sub(bytes, std::memory_order_relaxed);
    g_image_resident_count.fetch_sub(1u, std::memory_order_relaxed);
    hokka_image_release_reservation(bytes);
    return true;
}

// Replaces an evicted/empty slot with a freshly decoded buffer. On success the
// table owns the new buffer and its platform reservation.
bool hokka_image_replace_rgba(uint32_t img_id, uint8_t *rgba, uint32_t w, uint32_t h) {
    if (img_id == 0 || img_id > g_image_count || !rgba) return false;
    DecodedImage *im = &g_images[img_id - 1];
    size_t old_bytes = size_t(im->w) * im->h * 4;
    size_t new_bytes = size_t(w) * h * 4;
    if (new_bytes == 0 ||
        g_image_total_bytes - old_bytes + new_bytes > HOKKA_MAX_IMG_TOTAL_BYTES) {
        return false;
    }
    if (old_bytes) hokka_image_release_reservation(old_bytes);
    free(im->rgba);
    im->rgba = rgba;
    im->w = w;
    im->h = h;
    im->generation = ++g_image_next_generation;
    g_image_total_bytes = g_image_total_bytes - old_bytes + new_bytes;
    if (old_bytes) {
        g_image_resident_bytes.fetch_sub(old_bytes, std::memory_order_relaxed);
    } else {
        g_image_resident_count.fetch_add(1u, std::memory_order_relaxed);
    }
    uint64_t resident = g_image_resident_bytes.fetch_add(new_bytes, std::memory_order_relaxed) + new_bytes;
    uint64_t peak = g_image_resident_peak_bytes.load(std::memory_order_relaxed);
    while (resident > peak &&
           !g_image_resident_peak_bytes.compare_exchange_weak(peak, resident,
               std::memory_order_relaxed, std::memory_order_relaxed)) {
    }
    stats_pending_sub(new_bytes);
    return true;
}

// WIC decode implementation; the public wrapper records ledger outcomes.
static uint8_t *decode_rgba_wic(const uint8_t *data, size_t len,
                                uint32_t target_w, uint32_t target_h,
                                uint32_t *out_w, uint32_t *out_h) {
    if (!data || len == 0 || len > UINT32_MAX) return NULL;
    ComApartment com;

    // 1. Factory → in-memory stream → decoder → first frame.
    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&factory)))) return NULL;
    ComPtr<IWICStream> stream;
    if (FAILED(factory->CreateStream(&stream))) return NULL;
    // WIC reads from `data` without copying; it outlives the stream here.
    if (FAILED(stream->InitializeFromMemory(const_cast<BYTE *>(data),
                                            static_cast<DWORD>(len)))) return NULL;
    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(factory->CreateDecoderFromStream(stream.Get(), NULL,
                                                WICDecodeMetadataCacheOnDemand, &decoder))) return NULL;
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, &frame))) return NULL;

    // 2. Size gates before any allocation (OOM-bomb defense).
    UINT w = 0, h = 0;
    if (FAILED(frame->GetSize(&w, &h))) return NULL;
    if (w == 0 || h == 0 || w > HOKKA_MAX_IMG_DIM || h > HOKKA_MAX_IMG_DIM) return NULL;
    uint32_t tw = target_w ? target_w : w;
    uint32_t th = target_h ? target_h : h;
    if (target_w && !target_h) th = static_cast<uint32_t>(uint64_t(target_w) * h / w);
    if (target_h && !target_w) tw = static_cast<uint32_t>(uint64_t(target_h) * w / h);
    if (tw > w) tw = w;
    if (th > h) th = h;
    if (tw == 0 || th == 0) return NULL;
    size_t byte_sz = size_t(tw) * th * 4;
    // Reserve before allocation so concurrent workers cannot each spend the whole budget.
    if (!hokka_image_reserve(byte_sz)) {
        stats_budget_rejected();
        tls_budget_rejected = true;
        return NULL;
    }

    // 3. Scale in WIC, convert to 32bpp RGBA, and copy into our buffer.
    ComPtr<IWICBitmapScaler> scaler;
    ComPtr<IWICBitmapSource> source = frame;
    if (tw != w || th != h) {
        if (FAILED(factory->CreateBitmapScaler(&scaler))) {
            hokka_image_release_reservation(byte_sz);
            return NULL;
        }
        if (FAILED(scaler->Initialize(frame.Get(), tw, th, WICBitmapInterpolationModeFant))) {
            hokka_image_release_reservation(byte_sz);
            return NULL;
        }
        source = scaler;
    }
    uint8_t *rgba = static_cast<uint8_t *>(calloc(byte_sz, 1));
    if (!rgba) { hokka_image_release_reservation(byte_sz); return NULL; }
    stats_pending_add(byte_sz);
    ComPtr<IWICFormatConverter> conv;
    HRESULT hr = factory->CreateFormatConverter(&conv);
    if (SUCCEEDED(hr)) {
        hr = conv->Initialize(source.Get(), GUID_WICPixelFormat32bppRGBA,
                              WICBitmapDitherTypeNone, NULL, 0.0,
                              WICBitmapPaletteTypeCustom);
    }
    if (SUCCEEDED(hr)) {
        hr = conv->CopyPixels(NULL, tw * 4, static_cast<UINT>(byte_sz), rgba);
    }
    if (FAILED(hr)) {  // never adopt a blank/partial buffer
        stats_pending_sub(byte_sz);
        free(rgba);
        hokka_image_release_reservation(byte_sz);
        return NULL;
    }
    *out_w = tw;
    *out_h = th;
    return rgba;
}

// Reads intrinsic WIC dimensions without allocating RGBA.
// SKIP: WIC EXIF orientation is not transformed in this slice; Linux and
// macOS handle it, and native Windows evidence is still BLOCKED.
bool hokka_image_probe(const uint8_t *data, size_t len,
                       uint32_t *out_w, uint32_t *out_h) {
    if (!data || len == 0 || len > UINT32_MAX) return false;
    ComApartment com;
    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&factory)))) return false;
    ComPtr<IWICStream> stream;
    if (FAILED(factory->CreateStream(&stream))) return false;
    if (FAILED(stream->InitializeFromMemory(const_cast<BYTE *>(data),
                                            static_cast<DWORD>(len)))) return false;
    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(factory->CreateDecoderFromStream(stream.Get(), NULL,
                                                WICDecodeMetadataCacheOnDemand, &decoder))) return false;
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, &frame))) return false;
    UINT w = 0, h = 0;
    if (FAILED(frame->GetSize(&w, &h))) return false;
    if (w == 0 || h == 0 || w > HOKKA_MAX_IMG_DIM || h > HOKKA_MAX_IMG_DIM) return false;
    if (out_w) *out_w = w;
    if (out_h) *out_h = h;
    return true;
}

// Public sized decode: records one encoded submission and its outcome.
uint8_t *hokka_image_decode_rgba_sized(const uint8_t *data, size_t len,
                                       uint32_t target_w, uint32_t target_h,
                                       uint32_t *out_w, uint32_t *out_h) {
    if (!data || len == 0) { stats_failed(); return NULL; }
    stats_encoded(len);
    tls_budget_rejected = false;
    uint8_t *rgba = decode_rgba_wic(data, len, target_w, target_h, out_w, out_h);
    if (!rgba) {
        // A reservation refusal is a budget outcome, not a decoder failure.
        if (!tls_budget_rejected) stats_failed();
        return NULL;
    }
    stats_decoded(size_t(*out_w) * (*out_h) * 4);
    return rgba;
}

// Decodes at intrinsic size.
uint8_t *hokka_image_decode_rgba(const uint8_t *data, size_t len,
                                 uint32_t *out_w, uint32_t *out_h) {
    return hokka_image_decode_rgba_sized(data, len, 0, 0, out_w, out_h);
}

// Moves `delta` bytes into (+) or out of (-) the transient set; used by the
// shared SVG rasterizer in src/engine/images/decoder.c (#107).
void hokka_image_win_track_pending(int64_t delta) {
    if (delta >= 0) stats_pending_add(size_t(delta));
    else stats_pending_sub(size_t(-delta));
}

// Records one raster produced outside WIC (SVG, src/engine/images/decoder.c).
void hokka_image_win_track_decoded(size_t bytes) { stats_decoded(bytes); }

// Takes ownership of `rgba` on the engine thread, enforcing count and byte budgets. Frees it on refusal.
uint32_t hokka_image_adopt(uint8_t *rgba, uint32_t w, uint32_t h) {
    size_t byte_sz = size_t(w) * h * 4;
    if (!rgba || g_image_count >= HOKKA_MAX_IMAGES ||
        g_image_total_bytes + byte_sz > HOKKA_MAX_IMG_TOTAL_BYTES) {
        if (rgba) {
            stats_budget_rejected();
            stats_pending_sub(byte_sz);
            hokka_image_release_reservation(byte_sz);
            free(rgba);
        }
        return 0;
    }
    g_images[g_image_count].rgba = rgba;
    g_images[g_image_count].w = w;
    g_images[g_image_count].h = h;
    g_images[g_image_count].generation = ++g_image_next_generation;
    g_image_count += 1;
    g_image_count_published.fetch_add(1u);
    g_image_resident_count.fetch_add(1u);
    stats_adopted(byte_sz);
    return g_image_count;
}

// One-shot sized decode + adopt for callers that stay on the engine thread.
uint32_t hokka_image_decode_bytes_sized(const uint8_t *data, size_t len,
                                        uint32_t target_w, uint32_t target_h,
                                        uint32_t *out_w, uint32_t *out_h) {
    uint32_t w = 0, h = 0;
    uint8_t *rgba = hokka_image_decode_rgba_sized(data, len, target_w, target_h, &w, &h);
    uint32_t id = rgba ? hokka_image_adopt(rgba, w, h) : 0;
    if (id && out_w) *out_w = w;
    if (id && out_h) *out_h = h;
    return id;
}

uint32_t hokka_image_decode_bytes(const uint8_t *data, size_t len,
                                  uint32_t *out_w, uint32_t *out_h) {
    return hokka_image_decode_bytes_sized(data, len, 0, 0, out_w, out_h);
}

}  // extern "C"
