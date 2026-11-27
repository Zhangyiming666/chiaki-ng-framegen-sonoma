// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#define PL_LIBAV_IMPLEMENTATION 0
#include <libplacebo/utils/libav.h>
#include <libplacebo/vulkan.h>

extern "C" {
#include <libavformat/avformat.h>
}

#include <cstdio>
#include <cstdlib>

static void require(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "%s\n", message);
        std::exit(EXIT_FAILURE);
    }
}

static AVPixelFormat selectVideoToolbox(AVCodecContext *, const AVPixelFormat *formats)
{
    for (; *formats != AV_PIX_FMT_NONE; ++formats) {
        if (*formats == AV_PIX_FMT_VIDEOTOOLBOX)
            return *formats;
    }
    return AV_PIX_FMT_NONE;
}

int main(int argc, char **argv)
{
    require(argc == 2, "Expected one HDR10 fixture path");
    AVFormatContext *input = nullptr;
    require(avformat_open_input(&input, argv[1], nullptr, nullptr) == 0, "Could not open fixture");
    require(avformat_find_stream_info(input, nullptr) >= 0, "Fixture stream information missing");
    const AVCodec *decoder = nullptr;
    const int stream = av_find_best_stream(input, AVMEDIA_TYPE_VIDEO, -1, -1, &decoder, 0);
    require(stream >= 0 && decoder, "Video stream not found");
    auto *codec = avcodec_alloc_context3(decoder);
    require(codec && avcodec_parameters_to_context(codec, input->streams[stream]->codecpar) == 0,
            "Codec context could not be configured");
    require(av_hwdevice_ctx_create(&codec->hw_device_ctx, AV_HWDEVICE_TYPE_VIDEOTOOLBOX,
                                   nullptr, nullptr, 0) == 0, "VideoToolbox unavailable");
    codec->get_format = selectVideoToolbox;
    require(avcodec_open2(codec, decoder, nullptr) == 0, "HEVC decoder could not be opened");

    AVPacket *packet = av_packet_alloc();
    AVFrame *hw = av_frame_alloc();
    AVFrame *sw = av_frame_alloc();
    require(packet && hw && sw, "AVFrame allocation failed");
    int received = AVERROR(EAGAIN);
    while (received == AVERROR(EAGAIN) && av_read_frame(input, packet) == 0) {
        if (packet->stream_index == stream) {
            require(avcodec_send_packet(codec, packet) == 0, "HEVC packet rejected");
            received = avcodec_receive_frame(codec, hw);
        }
        av_packet_unref(packet);
    }
    require(received == 0 && hw->format == AV_PIX_FMT_VIDEOTOOLBOX, "No VideoToolbox frame decoded");
    require(av_hwframe_transfer_data(sw, hw, 0) == 0 && sw->format == AV_PIX_FMT_P010LE,
            "VideoToolbox frame did not transfer as P010");
    require(av_frame_copy_props(sw, hw) == 0, "Could not copy VideoToolbox frame properties");

    const pl_log log = pl_log_create(PL_API_VER, nullptr);
    pl_vulkan vk = pl_vulkan_create(log, &pl_vulkan_default_params);
    require(vk, "Vulkan device unavailable");
    pl_tex textures[4] = {};
    pl_frame mapped = {};
    pl_avframe_params mapping = {};
    mapping.frame = sw;
    mapping.tex = textures;
    require(pl_map_avframe_ex(vk->gpu, &mapped, &mapping), "libplacebo could not upload P010");
    require(mapped.num_planes == 2 && mapped.repr.bits.color_depth == 10
            && mapped.repr.bits.sample_depth == 16 && mapped.repr.bits.bit_shift == 6,
            "P010 bit encoding or plane count changed");
    require(mapped.color.primaries == PL_COLOR_PRIM_BT_2020 && mapped.color.transfer == PL_COLOR_TRC_PQ,
            "BT.2020 or PQ metadata lost on mapping");
    require(mapped.color.hdr.max_luma == 1000.0f && mapped.color.hdr.max_cll == 1000.0f
            && mapped.color.hdr.max_fall == 400.0f, "HDR10 static metadata lost on mapping");
    std::printf("P010 mapped as %s + %s, %d-bit color / %d-bit sample, shift %d, BT.2020/PQ, mastering %.0f nits, MaxCLL %.0f, MaxFALL %.0f\n",
                mapped.planes[0].texture->params.format->name, mapped.planes[1].texture->params.format->name,
                mapped.repr.bits.color_depth, mapped.repr.bits.sample_depth, mapped.repr.bits.bit_shift,
                mapped.color.hdr.max_luma, mapped.color.hdr.max_cll, mapped.color.hdr.max_fall);

    pl_unmap_avframe(vk->gpu, &mapped);
    for (auto &texture : textures)
        pl_tex_destroy(vk->gpu, &texture);
    pl_vulkan_destroy(&vk);
    auto owned_log = log;
    pl_log_destroy(&owned_log);
    av_frame_free(&sw);
    av_frame_free(&hw);
    av_packet_free(&packet);
    avcodec_free_context(&codec);
    avformat_close_input(&input);
}
