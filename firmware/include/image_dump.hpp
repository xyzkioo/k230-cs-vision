#pragma once

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

namespace chess {

// 零第三方库依赖：将 K230 VICAP 输出的 RGB888 Planar 直接保存为标准 24-bit BMP
inline bool save_rgbp888_as_bmp(const std::string& path,
                                const uint8_t* rgbp,
                                int width,
                                int height) {
    if (!rgbp || width <= 0 || height <= 0) return false;

    const int row_stride = ((width * 3 + 3) / 4) * 4;
    const uint32_t img_bytes = static_cast<uint32_t>(row_stride * height);
    const uint32_t file_size = 54 + img_bytes;

    uint8_t header[54] = {0};
    header[0] = 'B';
    header[1] = 'M';
    header[2] = static_cast<uint8_t>(file_size & 0xFF);
    header[3] = static_cast<uint8_t>((file_size >> 8) & 0xFF);
    header[4] = static_cast<uint8_t>((file_size >> 16) & 0xFF);
    header[5] = static_cast<uint8_t>((file_size >> 24) & 0xFF);
    header[10] = 54;

    header[14] = 40;
    header[18] = static_cast<uint8_t>(width & 0xFF);
    header[19] = static_cast<uint8_t>((width >> 8) & 0xFF);
    header[20] = static_cast<uint8_t>((width >> 16) & 0xFF);
    header[21] = static_cast<uint8_t>((width >> 24) & 0xFF);
    header[22] = static_cast<uint8_t>(height & 0xFF);
    header[23] = static_cast<uint8_t>((height >> 8) & 0xFF);
    header[24] = static_cast<uint8_t>((height >> 16) & 0xFF);
    header[25] = static_cast<uint8_t>((height >> 24) & 0xFF);
    header[26] = 1;
    header[28] = 24;

    std::ofstream ofs(path, std::ios::binary);
    if (!ofs.is_open()) {
        std::fprintf(stderr, "[Dump] Failed to open %s for writing.\n", path.c_str());
        return false;
    }
    ofs.write(reinterpret_cast<const char*>(header), sizeof(header));

    const size_t plane = static_cast<size_t>(width) * static_cast<size_t>(height);
    const uint8_t* R = rgbp;
    const uint8_t* G = rgbp + plane;
    const uint8_t* B = rgbp + plane * 2;

    std::vector<uint8_t> row_buf(static_cast<size_t>(row_stride), 0);
    for (int y = height - 1; y >= 0; --y) {
        const size_t row_off = static_cast<size_t>(y) * static_cast<size_t>(width);
        for (int x = 0; x < width; ++x) {
            const size_t idx = row_off + static_cast<size_t>(x);
            row_buf[x * 3 + 0] = B[idx];
            row_buf[x * 3 + 1] = G[idx];
            row_buf[x * 3 + 2] = R[idx];
        }
        ofs.write(reinterpret_cast<const char*>(row_buf.data()), row_stride);
    }
    return ofs.good();
}

} // namespace chess
