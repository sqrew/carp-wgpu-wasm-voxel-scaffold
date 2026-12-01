#pragma once
#include <webgpu/webgpu.h>
#include <string.h>
#include <stdbool.h>

#define RAYCAST_READBACK_FLOATS 2496
#define RAYCAST_READBACK_BYTES (RAYCAST_READBACK_FLOATS * sizeof(float))

static float latest_hit_pos[RAYCAST_READBACK_FLOATS] = {0.0f};
static bool is_mapping = false;

static void buffer_map_callback(WGPUMapAsyncStatus status, WGPUStringView message, void* userdata1, void* userdata2) {
    is_mapping = false;
    if (status == WGPUMapAsyncStatus_Success) {
        WGPUBuffer buffer = (WGPUBuffer)userdata1;
        const void* mapped = wgpuBufferGetConstMappedRange(buffer, 0, RAYCAST_READBACK_BYTES);
        if (mapped) {
            memcpy(latest_hit_pos, mapped, RAYCAST_READBACK_BYTES);
        }
        wgpuBufferUnmap(buffer);
    }
}

static void gpu_readback_hit_pos_async(WGPUBuffer buffer) {
    if (is_mapping) return;
    is_mapping = true;
    
    WGPUBufferMapCallbackInfo cb_info = {
        .nextInChain = NULL,
        .mode = WGPUCallbackMode_AllowProcessEvents,
        .callback = buffer_map_callback,
        .userdata1 = (void*)buffer,
        .userdata2 = NULL
    };
    
    wgpuBufferMapAsync(buffer, WGPUMapMode_Read, 0, RAYCAST_READBACK_BYTES, cb_info);
}

static float* gpu_readback_get_raw() { return latest_hit_pos; }

static float gpu_readback_get_hit_x() { return latest_hit_pos[0]; }
static float gpu_readback_get_hit_y() { return latest_hit_pos[1]; }
static float gpu_readback_get_hit_z() { return latest_hit_pos[2]; }
static float gpu_readback_get_hit_w() { return latest_hit_pos[3]; }

static float gpu_readback_get_succ_x() { return latest_hit_pos[4]; }
static float gpu_readback_get_succ_y() { return latest_hit_pos[5]; }
static float gpu_readback_get_succ_z() { return latest_hit_pos[6]; }
static float gpu_readback_get_succ_w() { return latest_hit_pos[7]; }

static float gpu_readback_get_succ0_x() { return latest_hit_pos[416]; }
static float gpu_readback_get_succ0_y() { return latest_hit_pos[417]; }
static float gpu_readback_get_succ0_z() { return latest_hit_pos[418]; }
static float gpu_readback_get_succ0_w() { return latest_hit_pos[419]; }

static float gpu_readback_get_succ1_x() { return latest_hit_pos[420]; }
static float gpu_readback_get_succ1_y() { return latest_hit_pos[421]; }
static float gpu_readback_get_succ1_z() { return latest_hit_pos[422]; }
static float gpu_readback_get_succ1_w() { return latest_hit_pos[423]; }

static float gpu_readback_get_jet_x() { return latest_hit_pos[8]; }
static float gpu_readback_get_jet_y() { return latest_hit_pos[9]; }
static float gpu_readback_get_jet_z() { return latest_hit_pos[10]; }
static float gpu_readback_get_jet_w() { return latest_hit_pos[11]; }

static float gpu_readback_get_match_snuff() { return latest_hit_pos[12]; }
static float gpu_readback_get_hit_mat() { return latest_hit_pos[13]; }
static float gpu_readback_get_hit_stress() { return latest_hit_pos[14]; }
static float gpu_readback_get_hit_splash() { return latest_hit_pos[15]; }

static WGPUBuffer gpu_readback_create_map_buffer(WGPUContext* ctx) {
    WGPUBufferDescriptor desc = {
        .nextInChain = NULL,
        .label = "RaycastMapBuffer",
        .usage = WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst,
        .size = RAYCAST_READBACK_BYTES,
        .mappedAtCreation = false
    };
    return wgpuDeviceCreateBuffer(ctx->device, &desc);
}
#include <stdio.h>

static bool gpu_readback_is_mapping() {
    return is_mapping;
}
static void gpu_readback_tick(WGPUContext* ctx) {
    wgpuInstanceProcessEvents(ctx->instance);
}

// --- Chunk Sync Readback ---
static bool is_mapping_chunk = false;
static float latest_chunk_data[32768 * 4];
static bool chunk_data_ready = false;

static void chunk_map_callback(WGPUMapAsyncStatus status, WGPUStringView message, void* userdata1, void* userdata2) {
    is_mapping_chunk = false;
    if (status == WGPUMapAsyncStatus_Success) {
        WGPUBuffer buffer = (WGPUBuffer)userdata1;
        const void* mapped = wgpuBufferGetConstMappedRange(buffer, 0, 32768 * 4 * sizeof(float));
        if (mapped) {
            memcpy(latest_chunk_data, mapped, 32768 * 4 * sizeof(float));
            chunk_data_ready = true;
        }
        wgpuBufferUnmap(buffer);
    }
}

static void gpu_readback_chunk_async(WGPUBuffer buffer) {
    if (is_mapping_chunk) return;
    is_mapping_chunk = true;
    chunk_data_ready = false;
    
    WGPUBufferMapCallbackInfo cb_info = {
        .nextInChain = NULL,
        .mode = WGPUCallbackMode_AllowProcessEvents,
        .callback = chunk_map_callback,
        .userdata1 = (void*)buffer,
        .userdata2 = NULL
    };
    
    wgpuBufferMapAsync(buffer, WGPUMapMode_Read, 0, 32768 * 4 * sizeof(float), cb_info);
}

static bool gpu_readback_is_chunk_mapping() {
    return is_mapping_chunk;
}

static bool gpu_readback_is_chunk_ready() {
    return chunk_data_ready;
}

static void gpu_readback_consume_chunk(float* out_data) {
    memcpy(out_data, latest_chunk_data, 32768 * 4 * sizeof(float));
    chunk_data_ready = false;
}

static bool gpu_readback_consume_chunk_diff(float* out_data) {
    bool changed = false;
    for (int i = 0; i < 32768 * 4; i += 4) {
        float n0 = latest_chunk_data[i];
        float o0 = out_data[i];
        if (fabsf(n0 - o0) > 0.25f) { changed = true; break; }
        float n1 = latest_chunk_data[i + 1];
        float o1 = out_data[i + 1];
        if ((n1 <= 0.0f) != (o1 <= 0.0f)) { changed = true; break; }
        if (fabsf(n1) < 1.35f && fabsf(n1 - o1) > 0.09f) { changed = true; break; }
        if (fabsf(latest_chunk_data[i + 2] - out_data[i + 2]) > 0.02f) { changed = true; break; }
        if (fabsf(latest_chunk_data[i + 3] - out_data[i + 3]) > 0.02f) { changed = true; break; }
    }
    memcpy(out_data, latest_chunk_data, 32768 * 4 * sizeof(float));
    chunk_data_ready = false;
    return changed;
}

static WGPUBuffer gpu_readback_create_chunk_map_buffer(WGPUContext* ctx) {
    WGPUBufferDescriptor desc = {
        .nextInChain = NULL,
        .label = "ChunkMapBuffer",
        .usage = WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst,
        .size = 32768 * 4 * sizeof(float),
        .mappedAtCreation = false
    };
    return wgpuDeviceCreateBuffer(ctx->device, &desc);
}

// --- Async GPU Particle-Projectile Hit Ringbuffer Readback (64 hits * 32B + 16B header = 2,064B, padded to 2,080B) ---
#define PROJ_HIT_MAX_EVENTS 64
#define PROJ_HIT_FLOATS 520
#define PROJ_HIT_BYTES (PROJ_HIT_FLOATS * sizeof(float))

static bool is_mapping_proj_hits = false;
static bool proj_hits_ready = false;
static union {
    float    f[PROJ_HIT_FLOATS];
    uint32_t u[PROJ_HIT_FLOATS];
} latest_proj_hits = {{0.0f}};

static void proj_hits_map_callback(WGPUMapAsyncStatus status, WGPUStringView message, void* userdata1, void* userdata2) {
    (void)message;
    (void)userdata2;
    is_mapping_proj_hits = false;
    if (status == WGPUMapAsyncStatus_Success) {
        WGPUBuffer buffer = (WGPUBuffer)userdata1;
        const void* mapped = wgpuBufferGetConstMappedRange(buffer, 0, PROJ_HIT_BYTES);
        if (mapped) {
            memcpy(latest_proj_hits.f, mapped, PROJ_HIT_BYTES);
            if (latest_proj_hits.u[0] > 0u) {
                proj_hits_ready = true;
            }
        }
        wgpuBufferUnmap(buffer);
    }
}

static WGPUBuffer gpu_readback_create_proj_map_buffer(WGPUContext* ctx) {
    WGPUBufferDescriptor desc = {
        .nextInChain = NULL,
        .usage = WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst,
        .size = PROJ_HIT_BYTES,
        .mappedAtCreation = false
    };
    return wgpuDeviceCreateBuffer(ctx->device, &desc);
}

static bool gpu_readback_is_proj_mapping() {
    return is_mapping_proj_hits;
}

static void gpu_readback_proj_hits_async(WGPUBuffer buffer) {
    if (is_mapping_proj_hits || !buffer) return;
    is_mapping_proj_hits = true;
    WGPUBufferMapCallbackInfo cb_info = {
        .nextInChain = NULL,
        .mode = WGPUCallbackMode_AllowProcessEvents,
        .callback = proj_hits_map_callback,
        .userdata1 = (void*)buffer,
        .userdata2 = NULL
    };
    wgpuBufferMapAsync(buffer, WGPUMapMode_Read, 0, PROJ_HIT_BYTES, cb_info);
}

static int gpu_readback_pop_proj_hit_count() {
    if (!proj_hits_ready) return 0;
    proj_hits_ready = false;
    uint32_t cnt = latest_proj_hits.u[0];
    if (cnt > PROJ_HIT_MAX_EVENTS) cnt = PROJ_HIT_MAX_EVENTS;
    latest_proj_hits.u[0] = 0u;
    return (int)cnt;
}

static float gpu_proj_hit_px(int k) { return latest_proj_hits.f[4 + k * 8 + 0]; }
static float gpu_proj_hit_py(int k) { return latest_proj_hits.f[4 + k * 8 + 1]; }
static float gpu_proj_hit_pz(int k) { return latest_proj_hits.f[4 + k * 8 + 2]; }
static float gpu_proj_hit_vx(int k) { return latest_proj_hits.f[4 + k * 8 + 4]; }
static float gpu_proj_hit_vy(int k) { return latest_proj_hits.f[4 + k * 8 + 5]; }
static float gpu_proj_hit_vz(int k) { return latest_proj_hits.f[4 + k * 8 + 6]; }
static int   gpu_proj_hit_slot(int k)    { return (int)(latest_proj_hits.u[4 + k * 8 + 3] & 0x1FFFu); }
static int   gpu_proj_hit_evt(int k)     { return (int)((latest_proj_hits.u[4 + k * 8 + 3] >> 13u) & 0x7u); }
static int   gpu_proj_hit_wall(int k)    { return (int)((latest_proj_hits.u[4 + k * 8 + 3] >> 16u) & 0x1u); }
static int   gpu_proj_hit_gen(int k)     { return (int)((latest_proj_hits.u[4 + k * 8 + 3] >> 17u) & 0x3FFFu); }
static int   gpu_proj_hit_faction(int k) { return (int)((latest_proj_hits.u[4 + k * 8 + 3] >> 31u) & 0x1u); }
static int   gpu_proj_hit_target(int k)  { return (int)(latest_proj_hits.u[4 + k * 8 + 7] & 0xFFFFu); }
static int   gpu_proj_hit_dist_dm(int k) { return (int)((latest_proj_hits.u[4 + k * 8 + 7] >> 16u) & 0xFFFFu); }
