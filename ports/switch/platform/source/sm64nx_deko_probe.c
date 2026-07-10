#include "sm64nx_deko_probe.h"

#include <stdint.h>

#include <deko3d.h>
#include <switch.h>

#define SM64NX_DEKO_FB_NUM 2
#define SM64NX_DEKO_FB_WIDTH 1280
#define SM64NX_DEKO_FB_HEIGHT 720
#define SM64NX_DEKO_CMDMEM_SIZE (16 * 1024)
#define SM64NX_DEKO_VISIBLE_FRAME_COUNT 6
#define SM64NX_DEKO_VISIBLE_FRAME_NS 300000000LL

static uint32_t sm64nx_align_u32(uint64_t value, uint32_t alignment) {
    const uint64_t aligned = (value + alignment - 1) & ~(uint64_t)(alignment - 1);
    return (uint32_t)aligned;
}

Sm64NxDekoProbeStatus sm64nx_deko_probe_clear(void) {
    Sm64NxDekoProbeStatus status = { 0 };
    status.acquired_slot = -1;

    DkDevice device = NULL;
    DkMemBlock framebuffer_mem = NULL;
    DkImage framebuffers[SM64NX_DEKO_FB_NUM];
    DkSwapchain swapchain = NULL;
    DkMemBlock command_mem = NULL;
    DkCmdBuf command_buffer = NULL;
    DkCmdList bind_framebuffer_cmds[SM64NX_DEKO_FB_NUM] = { 0 };
    DkCmdList clear_cmds[SM64NX_DEKO_VISIBLE_FRAME_COUNT] = { 0 };
    DkQueue queue = NULL;

    DkDeviceMaker device_maker;
    dkDeviceMakerDefaults(&device_maker);
    device = dkDeviceCreate(&device_maker);
    status.device_ok = device != NULL;
    if (!status.device_ok) {
        goto cleanup;
    }

    DkImageLayoutMaker image_layout_maker;
    dkImageLayoutMakerDefaults(&image_layout_maker, device);
    image_layout_maker.flags = DkImageFlags_UsageRender | DkImageFlags_UsagePresent | DkImageFlags_HwCompression;
    image_layout_maker.format = DkImageFormat_RGBA8_Unorm;
    image_layout_maker.dimensions[0] = SM64NX_DEKO_FB_WIDTH;
    image_layout_maker.dimensions[1] = SM64NX_DEKO_FB_HEIGHT;

    DkImageLayout framebuffer_layout;
    dkImageLayoutInitialize(&framebuffer_layout, &image_layout_maker);

    const uint32_t framebuffer_align = dkImageLayoutGetAlignment(&framebuffer_layout);
    const uint32_t framebuffer_size = sm64nx_align_u32(dkImageLayoutGetSize(&framebuffer_layout), framebuffer_align);

    DkMemBlockMaker mem_block_maker;
    dkMemBlockMakerDefaults(&mem_block_maker, device, SM64NX_DEKO_FB_NUM * framebuffer_size);
    mem_block_maker.flags = DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image;
    framebuffer_mem = dkMemBlockCreate(&mem_block_maker);
    status.framebuffer_mem_ok = framebuffer_mem != NULL;
    if (!status.framebuffer_mem_ok) {
        goto cleanup;
    }

    DkImage const* swapchain_images[SM64NX_DEKO_FB_NUM];
    for (unsigned int i = 0; i < SM64NX_DEKO_FB_NUM; i++) {
        swapchain_images[i] = &framebuffers[i];
        dkImageInitialize(&framebuffers[i], &framebuffer_layout, framebuffer_mem, i * framebuffer_size);
    }

    DkSwapchainMaker swapchain_maker;
    dkSwapchainMakerDefaults(&swapchain_maker, device, nwindowGetDefault(), swapchain_images, SM64NX_DEKO_FB_NUM);
    swapchain = dkSwapchainCreate(&swapchain_maker);
    status.swapchain_ok = swapchain != NULL;
    if (!status.swapchain_ok) {
        goto cleanup;
    }

    dkMemBlockMakerDefaults(&mem_block_maker, device, SM64NX_DEKO_CMDMEM_SIZE);
    mem_block_maker.flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached;
    command_mem = dkMemBlockCreate(&mem_block_maker);
    status.command_mem_ok = command_mem != NULL;
    if (!status.command_mem_ok) {
        goto cleanup;
    }

    DkCmdBufMaker command_buffer_maker;
    dkCmdBufMakerDefaults(&command_buffer_maker, device);
    command_buffer = dkCmdBufCreate(&command_buffer_maker);
    status.command_buffer_ok = command_buffer != NULL;
    if (!status.command_buffer_ok) {
        goto cleanup;
    }

    dkCmdBufAddMemory(command_buffer, command_mem, 0, SM64NX_DEKO_CMDMEM_SIZE);

    for (unsigned int i = 0; i < SM64NX_DEKO_FB_NUM; i++) {
        DkImageView image_view;
        dkImageViewDefaults(&image_view, &framebuffers[i]);
        dkCmdBufBindRenderTarget(command_buffer, &image_view, NULL);
        bind_framebuffer_cmds[i] = dkCmdBufFinishList(command_buffer);
    }

    const DkViewport viewport = { 0.0f, 0.0f, (float)SM64NX_DEKO_FB_WIDTH, (float)SM64NX_DEKO_FB_HEIGHT, 0.0f, 1.0f };
    const DkScissor scissor = { 0, 0, SM64NX_DEKO_FB_WIDTH, SM64NX_DEKO_FB_HEIGHT };
    const float clear_colors[SM64NX_DEKO_VISIBLE_FRAME_COUNT][3] = {
        { 0.85f, 0.05f, 0.05f },
        { 0.05f, 0.55f, 0.12f },
        { 0.05f, 0.15f, 0.85f },
        { 0.85f, 0.05f, 0.05f },
        { 0.05f, 0.55f, 0.12f },
        { 0.05f, 0.15f, 0.85f },
    };

    for (unsigned int i = 0; i < SM64NX_DEKO_VISIBLE_FRAME_COUNT; i++) {
        dkCmdBufSetViewports(command_buffer, 0, &viewport, 1);
        dkCmdBufSetScissors(command_buffer, 0, &scissor, 1);
        dkCmdBufClearColorFloat(command_buffer, 0, DkColorMask_RGBA,
                                clear_colors[i][0], clear_colors[i][1], clear_colors[i][2], 1.0f);
        clear_cmds[i] = dkCmdBufFinishList(command_buffer);
    }

    status.command_lists_ok = true;
    for (unsigned int i = 0; i < SM64NX_DEKO_FB_NUM; i++) {
        status.command_lists_ok = status.command_lists_ok && bind_framebuffer_cmds[i] != 0;
    }
    for (unsigned int i = 0; i < SM64NX_DEKO_VISIBLE_FRAME_COUNT; i++) {
        status.command_lists_ok = status.command_lists_ok && clear_cmds[i] != 0;
    }
    if (!status.command_lists_ok) {
        goto cleanup;
    }

    DkQueueMaker queue_maker;
    dkQueueMakerDefaults(&queue_maker, device);
    queue_maker.flags = DkQueueFlags_Graphics;
    queue = dkQueueCreate(&queue_maker);
    status.queue_ok = queue != NULL;
    if (!status.queue_ok) {
        goto cleanup;
    }

    for (int frame = 0; frame < SM64NX_DEKO_VISIBLE_FRAME_COUNT; frame++) {
        status.acquired_slot = dkQueueAcquireImage(queue, swapchain);
        status.acquire_ok = status.acquired_slot >= 0 && status.acquired_slot < SM64NX_DEKO_FB_NUM;
        if (!status.acquire_ok) {
            goto cleanup;
        }

        dkQueueSubmitCommands(queue, bind_framebuffer_cmds[status.acquired_slot]);
        dkQueueSubmitCommands(queue, clear_cmds[frame]);
        dkQueuePresentImage(queue, swapchain, status.acquired_slot);
        dkQueueWaitIdle(queue);
        if (dkQueueIsInErrorState(queue)) {
            goto cleanup;
        }
        status.present_count++;
        status.visible_frame_count++;
        svcSleepThread(SM64NX_DEKO_VISIBLE_FRAME_NS);
    }

    status.clear_present_ok = status.present_count > 0;
    status.multi_present_ok = status.present_count >= 3;
    status.visible_sequence_ok = status.visible_frame_count == SM64NX_DEKO_VISIBLE_FRAME_COUNT;

cleanup:
    if (queue != NULL) {
        dkQueueWaitIdle(queue);
        dkQueueDestroy(queue);
    }
    if (command_buffer != NULL) {
        dkCmdBufDestroy(command_buffer);
    }
    if (command_mem != NULL) {
        dkMemBlockDestroy(command_mem);
    }
    if (swapchain != NULL) {
        dkSwapchainDestroy(swapchain);
    }
    if (framebuffer_mem != NULL) {
        dkMemBlockDestroy(framebuffer_mem);
    }
    if (device != NULL) {
        dkDeviceDestroy(device);
    }

    status.shutdown_ok = true;
    return status;
}
