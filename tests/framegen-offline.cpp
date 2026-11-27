// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include "frameinterpolator.h"

#include <QLoggingCategory>
#include <libplacebo/shaders/custom.h>

#include <algorithm>
#include <cmath>
#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>
#include <thread>

Q_LOGGING_CATEGORY(chiakiGui, "chiaki.gui")
using Pixels = std::vector<uint8_t>;

static void check(bool condition, const char *message)
{
    if (!condition)
        throw std::runtime_error(message);
}

struct VulkanContext {
    pl_log log = nullptr;
    pl_vulkan vk = nullptr;

    ~VulkanContext()
    {
        pl_vulkan_destroy(&vk);
        pl_log_destroy(&log);
    }
};

struct TestFrame {
    pl_gpu gpu;
    pl_frame frame = {};

    explicit TestFrame(pl_gpu gpu) : gpu(gpu) {}
    ~TestFrame()
    {
        for (int i = 0; i < frame.num_planes; ++i)
            pl_tex_destroy(gpu, &frame.planes[i].texture);
    }

    void upload(int width, int height, const Pixels &y, const Pixels &uv)
    {
        frame.num_planes = 2;
        for (int i = 0; i < frame.num_planes; ++i) {
            pl_tex_params params = {};
            params.w = i == 0 ? width : width / 2;
            params.h = i == 0 ? height : height / 2;
            params.format = pl_find_named_fmt(gpu, i == 0 ? "r8" : "rg8");
            params.sampleable = true;
            params.initial_data = i == 0 ? y.data() : uv.data();
            frame.planes[i].texture = pl_tex_create(gpu, &params);
            check(frame.planes[i].texture != nullptr, "Could not upload an NV12 plane");
            frame.planes[i].components = i == 0 ? 1 : 2;
            frame.planes[i].component_mapping[0] = i == 0 ? 0 : 1;
            frame.planes[i].component_mapping[1] = i == 0 ? -1 : 2;
        }
        frame.crop = {0, 0, float(width), float(height)};
        frame.repr.sys = PL_COLOR_SYSTEM_BT_709;
        frame.repr.levels = PL_COLOR_LEVELS_LIMITED;
    }
};

static Pixels translated(int width, int height, int shift, int variant = 0)
{
    Pixels pixels(width * height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int sx = x + 128 - shift;
            const int grid = (sx / 13 + y / 17) % 2;
            const unsigned grain = (53u * (sx % 71) ^ 29u * (y % 61)) & 63u;
            const uint8_t luma = 40 + 95 * grid + grain;
            pixels[y * width + x] = variant ? uint8_t(230 - luma) : luma;
        }
    }
    return pixels;
}

template <typename Sample = uint8_t>
static std::vector<Sample> sampleLuma(pl_gpu gpu, pl_tex source, pl_fmt format = nullptr)
{
    pl_tex_params params = source->params;
    params.host_readable = true;
    if (format)
        params.format = format;
    params.initial_data = nullptr;
    pl_tex target = pl_tex_create(gpu, &params);
    check(target != nullptr, "Could not create test readback texture");

    pl_dispatch dispatch = pl_dispatch_create(nullptr, gpu);
    pl_shader shader = pl_dispatch_begin(dispatch);
    pl_shader_desc binding[2] = {};
    binding[0].desc.name = "src_y";
    binding[0].desc.type = PL_DESC_SAMPLED_TEX;
    binding[0].binding.object = source;
    binding[1].desc.name = "dst_y";
    binding[1].desc.type = PL_DESC_STORAGE_IMG;
    binding[1].desc.access = PL_DESC_ACCESS_WRITEONLY;
    binding[1].binding.object = target;
    pl_custom_shader custom = {};
    custom.body = R"(
        ivec2 p = ivec2(gl_GlobalInvocationID.xy);
        if (all(lessThan(p, imageSize(dst_y))))
            imageStore(dst_y, p, vec4(texelFetch(src_y, p, 0).r));
    )";
    custom.compute = true;
    custom.compute_group_size[0] = 8;
    custom.compute_group_size[1] = 8;
    custom.descriptors = binding;
    custom.num_descriptors = 2;

    bool success = pl_shader_custom(shader, &custom);
    if (success) {
        pl_dispatch_compute_params compute = {};
        compute.shader = &shader;
        compute.dispatch_size[0] = (params.w + 7) / 8;
        compute.dispatch_size[1] = (params.h + 7) / 8;
        compute.dispatch_size[2] = 1;
        success = pl_dispatch_compute(dispatch, &compute);
    } else {
        pl_dispatch_abort(dispatch, &shader);
    }

    std::vector<Sample> pixels(params.w * params.h);
    if (success) {
        pl_tex_transfer_params transfer = {};
        transfer.tex = target;
        transfer.ptr = pixels.data();
        success = pl_tex_download(gpu, &transfer);
    }
    pl_dispatch_destroy(&dispatch);
    pl_tex_destroy(gpu, &target);
    check(success, "Could not read back shader-generated luma");
    return pixels;
}

static double error(const Pixels &actual, const Pixels &expected, int w, int h)
{
    double total = 0;
    for (int y = 48; y < h - 48; ++y)
        for (int x = 96; x < w - 96; ++x)
            total += std::abs(int(actual[y * w + x]) - int(expected[y * w + x]));
    return total / ((w - 192) * (h - 96));
}

static void exercise(VulkanContext &ctx, int w, int h, int quality, int outputs = 1)
{
    pl_gpu gpu = ctx.vk->gpu;
    const Pixels uv(w * h / 2, 128);
    Pixels a_pixels = translated(w, h, 0);
    Pixels b_pixels = translated(w, h, 12);
    Pixels expected = translated(w, h, 6);
    Pixels blended(a_pixels.size());
    for (size_t i = 0; i < blended.size(); ++i)
        blended[i] = (unsigned(a_pixels[i]) + b_pixels[i]) / 2;

    TestFrame a(gpu), b(gpu), duplicate(gpu), cut(gpu), fast(gpu);
    a.upload(w, h, a_pixels, uv);
    b.upload(w, h, b_pixels, uv);
    duplicate.upload(w, h, b_pixels, uv);
    Pixels cut_pixels = translated(w, h, 0, 1);
    cut.upload(w, h, cut_pixels, uv);
    Pixels fast_pixels = translated(w, h, 56);
    fast.upload(w, h, fast_pixels, uv);

    std::unique_ptr<FrameInterpolator> fg(FrameInterpolator::create(ctx.log, ctx.vk, quality));
    check(fg && fg->usesComputeFlow(), "Did not initialize the compute flow engine");
    check(!fg->interpolate(nullptr, &a.frame), "Generated a frame before receiving a pair");
    check(fg->interpolate(&a.frame, &b.frame, outputs), "Could not generate a midpoint");
    check(fg->generatedCount() == outputs, "Unexpected output count");
    if (outputs == 3) {
        const auto first = sampleLuma(gpu, fg->midFrame(0)->planes[0].texture);
        const auto last = sampleLuma(gpu, fg->midFrame(2)->planes[0].texture);
        check(first != last && first != a_pixels && last != b_pixels, "Quarter phases repeated an image");
        std::cout << "quarter phase errors " << error(first, translated(w, h, 3), w, h)
                  << "/" << error(first, translated(w, h, 9), w, h) << ", "
                  << error(last, translated(w, h, 3), w, h) << "/" << error(last, translated(w, h, 9), w, h)
                  << std::endl;
        check(error(first, translated(w, h, 3), w, h) < error(first, translated(w, h, 9), w, h),
              "Quarter phase is out of order");
        check(error(last, translated(w, h, 9), w, h) < error(last, translated(w, h, 3), w, h),
              "Three-quarter phase is out of order");
    }
    Pixels mid = sampleLuma(gpu, fg->midFrame(outputs / 2)->planes[0].texture);
    const double mid_error = error(mid, expected, w, h);
    const double a_error = error(a_pixels, expected, w, h);
    const double b_error = error(b_pixels, expected, w, h);
    const double blend_error = error(blended, expected, w, h);
    std::cout << w << 'x' << h << " quality=" << quality
              << " outputs=" << outputs << " midpoint_mae=" << mid_error << " A_mae=" << a_error
              << " B_mae=" << b_error << " blend_mae=" << blend_error << '\n';
    check(mid_error < 0.75 * std::min(blend_error, std::min(a_error, b_error)),
          "GPU midpoint did not improve on both duplicate frames and a blind blend");

    check(fg->interpolate(&b.frame, &duplicate.frame), "Identical inputs failed");
    mid = sampleLuma(gpu, fg->midFrame()->planes[0].texture);
    std::cout << "duplicate_pair_mae=" << error(mid, b_pixels, w, h) << '\n';
    check(error(mid, b_pixels, w, h) <= 1.0, "Identical inputs produced visible changes");

    check(fg->interpolate(&duplicate.frame, &cut.frame), "Scene cut pair failed");
    mid = sampleLuma(gpu, fg->midFrame()->planes[0].texture);
    std::cout << "scene_cut_mae_to_new_scene=" << error(mid, cut_pixels, w, h) << '\n';

    fg->reset();
    check(!fg->interpolate(nullptr, &a.frame), "Generated across a reset");
    check(fg->interpolate(&a.frame, &fast.frame), "Fast pan pair failed");
    mid = sampleLuma(gpu, fg->midFrame()->planes[0].texture);
    std::cout << "fast_pan_midpoint_mae=" << error(mid, translated(w, h, 28), w, h) << '\n';

    constexpr unsigned pairs = 60;
    fg->reset();
    check(!fg->interpolate(nullptr, &a.frame), "Warm-up produced a frame without history");
    pl_gpu_finish(gpu);
    fg->takeGpuStats();
    const auto start = std::chrono::steady_clock::now();
    for (unsigned i = 0; i < pairs; ++i) {
        const pl_frame *prev = i % 2 == 0 ? &a.frame : &b.frame;
        const pl_frame *next = i % 2 == 0 ? &b.frame : &a.frame;
        check(fg->interpolate(prev, next, outputs) && fg->generatedCount() == outputs, "Batch interpolation failed");
        if (i % 3 == 2)
            pl_gpu_finish(gpu);
    }
    const double elapsed_ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    const auto stats = fg->takeGpuStats();
    std::cout << "pairs=" << pairs << " wall_ms_per_pair=" << elapsed_ms / pairs
              << " gpu_avg_ms=" << stats.total_avg << " gpu_p99_upper_ms=" << stats.total_p99_ub
              << " gpu_mid_samples=" << stats.mid.n << '\n';
    if (w == 1920 && h == 1080 && quality == 2 && outputs == 1) {
        using Clock = std::chrono::steady_clock;
        constexpr unsigned samples = 120;
        for (bool throughput : {false, true}) {
            fg->reset();
            fg->interpolate(nullptr, &a.frame);
            check(fg->interpolate(&a.frame, &b.frame, 1, throughput), "60 FPS midpoint warmup failed");
            const auto warmed = sampleLuma(gpu, fg->midFrame()->planes[0].texture);
            check(error(warmed, expected, w, h) < 0.75 * std::min(blend_error, std::min(a_error, b_error)),
                  "60 FPS midpoint did not improve on source frames and blind blending");
            pl_gpu_finish(gpu);
            std::vector<double> ready;
            unsigned missed_slot = 0;
            const auto epoch = Clock::now();
            for (unsigned i = 0; i < samples; ++i) {
                const auto due = epoch + std::chrono::nanoseconds(i * 1000000000ULL / 60);
                std::this_thread::sleep_until(due);
                const auto *prev = i % 2 == 0 ? &b.frame : &a.frame;
                const auto *next = i % 2 == 0 ? &a.frame : &b.frame;
                check(fg->interpolate(prev, next, 1, throughput), "60 FPS source pair did not interpolate");
                pl_gpu_finish(gpu);
                const auto ms = std::chrono::duration<double, std::milli>(Clock::now() - due).count();
                ready.push_back(ms);
                if (ms > 1000.0 / 120)
                    ++missed_slot;
            }
            std::sort(ready.begin(), ready.end());
            std::cout << "1080p SDR 60->120 GPU readiness throughput=" << throughput << " trials=" << samples
                      << " p50_ms=" << ready[59] << " p95_ms=" << ready[113]
                      << " p99_ms=" << ready[118] << " over_8.33ms=" << missed_slot << '\n';
        }
    }

}

static void loadHdrPatch(TestFrame &frame, int w, int h, int value, bool full)
{
    std::vector<uint16_t> luma(w * h, uint16_t(value << 6));
    const uint16_t black = full ? 0 : 64 << 6;
    const uint16_t peak = full ? 1023 << 6 : 940 << 6;
    for (int row = 0; row < h; ++row) {
        std::fill_n(luma.data() + row * w, w / 4, black);
        std::fill_n(luma.data() + row * w + 3 * w / 4, w / 4, peak);
    }
    const std::vector<uint16_t> chroma(w * h / 2, 512 << 6);
    frame.frame.num_planes = 2;
    for (int plane = 0; plane < 2; ++plane) {
        pl_tex_params params = {};
        params.w = plane ? w / 2 : w;
        params.h = plane ? h / 2 : h;
        params.format = pl_find_named_fmt(frame.gpu, plane ? "rg16" : "r16");
        params.sampleable = true;
        params.initial_data = plane ? chroma.data() : luma.data();
        frame.frame.planes[plane].texture = pl_tex_create(frame.gpu, &params);
        check(frame.frame.planes[plane].texture != nullptr, "P010 texture creation failed");
    }
    frame.frame.crop = {0, 0, float(w), float(h)};
    frame.frame.repr.sys = PL_COLOR_SYSTEM_BT_2020_NC;
    frame.frame.repr.levels = full ? PL_COLOR_LEVELS_FULL : PL_COLOR_LEVELS_LIMITED;
    frame.frame.repr.bits = {16, 10, 6};
    frame.frame.color.primaries = PL_COLOR_PRIM_BT_2020;
    frame.frame.color.transfer = PL_COLOR_TRC_PQ;
    frame.frame.color.hdr.max_luma = 1000;
}

static double linearPqMix(double a, double b, double phase)
{
    constexpr double m1 = 0.1593017578125, m2 = 78.84375;
    constexpr double c1 = 0.8359375, c2 = 18.8515625, c3 = 18.6875;
    const auto toLinear = [](double p) {
        const double power = std::pow(p, 1.0 / m2);
        return std::pow(std::max(power - c1, 0.0) / (c2 - c3 * power), 1.0 / m1);
    };
    const double light = toLinear(a) * (1.0 - phase) + toLinear(b) * phase;
    const double power = std::pow(light, m1);
    return std::pow((c1 + c2 * power) / (1 + c3 * power), m2);
}

static void exerciseHdr(VulkanContext &ctx, bool full, int outputs)
{
    const int w = 1920, h = 1080;
    const int first = full ? 550 : 536, last = first + 28;
    pl_gpu gpu = ctx.vk->gpu;
    TestFrame a(gpu), b(gpu);
    loadHdrPatch(a, w, h, first, full);
    loadHdrPatch(b, w, h, last, full);
    std::unique_ptr<FrameInterpolator> fg(FrameInterpolator::create(ctx.log, ctx.vk, 2));
    check(bool(fg), "HDR interpolator failed to initialize");
    check(!fg->interpolate(nullptr, &a.frame), "HDR frame generated without history");
    check(fg->interpolate(&a.frame, &b.frame, outputs, outputs == 1) && fg->generatedCount() == outputs,
          "HDR synthesis did not provide the requested phases");
    double maxError = 0;
    for (int i = 0; i < outputs; ++i) {
        const auto *mid = fg->midFrame(i);
        check(mid->num_planes == 1 && mid->color.transfer == PL_COLOR_TRC_PQ
              && mid->color.primaries == PL_COLOR_PRIM_BT_2020 && mid->color.hdr.max_luma == 1000,
              "HDR output metadata or RGB format changed");
        const auto readback = sampleLuma<float>(gpu, mid->planes[0].texture, pl_find_named_fmt(gpu, "r32f"));
        const double phase = double(i + 1) / (outputs + 1);
        const double offset = full ? 0 : 64;
        const double scale = full ? 1023 : 876;
        const double aCode = (first - offset) / scale, bCode = (last - offset) / scale;
        const double expected = linearPqMix(aCode, bCode, phase);
        const double error = std::abs(readback[h / 2 * w + w / 2] - expected);
        maxError = std::max(maxError, error);
        check(error < 0.00055, "HDR synthesis deviates from the linear-light PQ reference");
        check(readback[h / 2 * w + w / 8] < 0.0001, "HDR black lifted after synthesis");
        check(readback[h / 2 * w + 7 * w / 8] > 0.999, "HDR peak clipped or remapped by the shader");
    }
    constexpr unsigned pairs = 60;
    pl_gpu_finish(gpu);
    fg->takeGpuStats();
    const auto start = std::chrono::steady_clock::now();
    for (unsigned i = 0; i < pairs; ++i) {
        const auto *prev = i % 2 == 0 ? &b.frame : &a.frame;
        const auto *next = i % 2 == 0 ? &a.frame : &b.frame;
        check(fg->interpolate(prev, next, outputs, outputs == 1), "HDR batch interpolation failed");
        if (i % 3 == 2)
            pl_gpu_finish(gpu);
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::cout << "1080p HDR " << (full ? "full" : "limited") << " outputs=" << outputs
              << " max_pq_error=" << maxError << " wall_ms_per_pair=" << ms / pairs
              << " gpu_avg_ms=" << fg->takeGpuStats().total_avg << std::endl;
}

int main()
{
    try {
        VulkanContext ctx;
        pl_log_params log_params = {};
        log_params.log_cb = pl_log_simple;
        log_params.log_level = PL_LOG_INFO;
        ctx.log = pl_log_create(PL_API_VER, &log_params);
        pl_vulkan_params params = pl_vulkan_default_params;
        ctx.vk = pl_vulkan_create(ctx.log, &params);
        check(ctx.vk != nullptr, "Could not initialize MoltenVK/libplacebo");
        exercise(ctx, 1280, 720, 2);
        exercise(ctx, 1920, 1080, 2);
        exercise(ctx, 1920, 1080, 1);
        exerciseHdr(ctx, false, 1);
        exerciseHdr(ctx, true, 3);
        exerciseHdr(ctx, false, 3);
        exercise(ctx, 1280, 720, 2, 3);
        exercise(ctx, 1920, 1080, 2, 3);
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
