#include <gtest/gtest.h>

#include "utils/DDSUtils.h"

#include <cmath>
#include <cstdint>
#include <dxgiformat.h>
#include <filesystem>
#include <vector>

using namespace tpbr;

namespace
{
double correlation(const std::vector<uint8_t>& rgba, size_t channel, const std::vector<uint8_t>& reference)
{
    const size_t n = reference.size();
    double meanA = 0.0;
    double meanB = 0.0;
    for (size_t i = 0; i < n; ++i)
    {
        meanA += rgba[i * 4 + channel];
        meanB += reference[i];
    }
    meanA /= static_cast<double>(n);
    meanB /= static_cast<double>(n);

    double cov = 0.0;
    double varA = 0.0;
    double varB = 0.0;
    for (size_t i = 0; i < n; ++i)
    {
        const double a = rgba[i * 4 + channel] - meanA;
        const double b = reference[i] - meanB;
        cov += a * b;
        varA += a * a;
        varB += b * b;
    }
    return cov / std::sqrt(varA * varB);
}
} // namespace

// BC5 stores the two normal channels (R = X, G = Y) as BC5_UNORM and compresses the whole mip chain.
// This is the format the Normal slot now offers, so a swapped channel or a mip-0-only file here would
// ship a wrong normal map.
TEST(DDSUtils, SaveBC5_WritesUnsignedBC5WithFullMipChain)
{
    // No COM initialization here on purpose: this thread has no apartment, the way the export worker
    // thread does not, and saveDDS_BC5 still has to produce the mip chain.
    const int width = 64;
    const int height = 32;
    const size_t pixelCount = static_cast<size_t>(width) * height;

    std::vector<uint8_t> pixels(pixelCount * 4);
    std::vector<uint8_t> red(pixelCount);
    std::vector<uint8_t> green(pixelCount);
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            const size_t i = static_cast<size_t>(y) * width + x;
            red[i] = static_cast<uint8_t>(x * 4);
            green[i] = static_cast<uint8_t>(y * 8);
            pixels[i * 4 + 0] = red[i];
            pixels[i * 4 + 1] = green[i];
            pixels[i * 4 + 2] = 0;
            pixels[i * 4 + 3] = 255;
        }
    }

    const auto path = std::filesystem::temp_directory_path() / "tpbr_ddsutils_bc5_test.dds";
    ASSERT_TRUE(DDSUtils::saveDDS_BC5(path, width, height, pixels.data()));

    DDSUtils::DDSInfo info;
    ASSERT_TRUE(DDSUtils::getDDSInfo(path, info));
    EXPECT_EQ(info.dxgiFormat, static_cast<uint32_t>(DXGI_FORMAT_BC5_UNORM));
    EXPECT_EQ(info.width, width);
    EXPECT_EQ(info.height, height);
    EXPECT_EQ(info.mipLevels, static_cast<size_t>(7)); // 64, 32, 16, 8, 4, 2, 1

    int outWidth = 0;
    int outHeight = 0;
    std::vector<uint8_t> decoded;
    ASSERT_TRUE(DDSUtils::loadDDS(path, outWidth, outHeight, decoded));
    ASSERT_EQ(outWidth, width);
    ASSERT_EQ(outHeight, height);
    ASSERT_EQ(decoded.size(), pixels.size());

    EXPECT_GT(correlation(decoded, 0, red), 0.95) << "BC5 red channel does not follow the source R (X)";
    EXPECT_GT(correlation(decoded, 1, green), 0.95) << "BC5 green channel does not follow the source G (Y)";
    EXPECT_LT(correlation(decoded, 1, red), 0.5) << "BC5 red and green look swapped";
    for (size_t i = 0; i < pixelCount; ++i)
        ASSERT_EQ(decoded[i * 4 + 2], 0) << "BC5 has no blue channel, pixel " << i;

    std::error_code ec;
    std::filesystem::remove(path, ec);
}
