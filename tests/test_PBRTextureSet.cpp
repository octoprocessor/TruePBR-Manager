#include <gtest/gtest.h>

#include "core/PBRTextureSet.h"

using namespace tpbr;

// ─── slotSuffix ────────────────────────────────────────────

TEST(PBRTextureSet, SlotSuffix_Diffuse)
{
    EXPECT_STREQ(slotSuffix(PBRTextureSlot::Diffuse), ".dds");
}

TEST(PBRTextureSet, SlotSuffix_Normal)
{
    EXPECT_STREQ(slotSuffix(PBRTextureSlot::Normal), "_n.dds");
}

TEST(PBRTextureSet, SlotSuffix_RMAOS)
{
    EXPECT_STREQ(slotSuffix(PBRTextureSlot::RMAOS), "_rmaos.dds");
}

TEST(PBRTextureSet, SlotSuffix_Emissive)
{
    EXPECT_STREQ(slotSuffix(PBRTextureSlot::Emissive), "_g.dds");
}

TEST(PBRTextureSet, SlotSuffix_Displacement)
{
    EXPECT_STREQ(slotSuffix(PBRTextureSlot::Displacement), "_p.dds");
}

// ─── slotDisplayName ───────────────────────────────────────

TEST(PBRTextureSet, SlotDisplayName_NotEmpty)
{
    EXPECT_NE(std::string(slotDisplayName(PBRTextureSlot::Diffuse)), "");
    EXPECT_NE(std::string(slotDisplayName(PBRTextureSlot::Normal)), "");
    EXPECT_NE(std::string(slotDisplayName(PBRTextureSlot::RMAOS)), "");
}

// ─── defaultCompressionForSlot ─────────────────────────────

TEST(PBRTextureSet, DefaultCompression_Diffuse_BC7sRGB)
{
    EXPECT_EQ(defaultCompressionForSlot(PBRTextureSlot::Diffuse), DDSCompressionMode::BC7_sRGB);
}

TEST(PBRTextureSet, DefaultCompression_Normal_BC7Linear)
{
    EXPECT_EQ(defaultCompressionForSlot(PBRTextureSlot::Normal), DDSCompressionMode::BC7_Linear);
}

TEST(PBRTextureSet, DefaultCompression_RMAOS_BC7Linear)
{
    EXPECT_EQ(defaultCompressionForSlot(PBRTextureSlot::RMAOS), DDSCompressionMode::BC7_Linear);
}

TEST(PBRTextureSet, DefaultCompression_Emissive_BC6H)
{
    EXPECT_EQ(defaultCompressionForSlot(PBRTextureSlot::Emissive), DDSCompressionMode::BC6H_UF16);
}

TEST(PBRTextureSet, DefaultCompression_Displacement_BC4)
{
    EXPECT_EQ(defaultCompressionForSlot(PBRTextureSlot::Displacement), DDSCompressionMode::BC4_Linear);
}

// ─── compressionModeKey / tryParseCompressionMode round-trip ──

TEST(PBRTextureSet, CompressionMode_RoundTrip)
{
    DDSCompressionMode modes[] = {DDSCompressionMode::BC7_sRGB,    DDSCompressionMode::BC7_Linear,
                                  DDSCompressionMode::BC3_sRGB,    DDSCompressionMode::BC3_Linear,
                                  DDSCompressionMode::BC6H_UF16,   DDSCompressionMode::BC5_Linear,
                                  DDSCompressionMode::BC4_Linear,  DDSCompressionMode::BC1_sRGB,
                                  DDSCompressionMode::BC1_Linear,  DDSCompressionMode::RGBA8_sRGB,
                                  DDSCompressionMode::RGBA8_Linear};

    for (auto mode : modes)
    {
        std::string key = compressionModeKey(mode);
        EXPECT_FALSE(key.empty()) << "Key for mode " << static_cast<int>(mode) << " is empty";

        DDSCompressionMode parsed;
        EXPECT_TRUE(tryParseCompressionMode(key, parsed)) << "Failed to parse key: " << key;
        EXPECT_EQ(parsed, mode) << "Round-trip failed for key: " << key;
    }
}

TEST(PBRTextureSet, CompressionMode_InvalidKey)
{
    DDSCompressionMode mode;
    EXPECT_FALSE(tryParseCompressionMode("invalid_key", mode));
    EXPECT_FALSE(tryParseCompressionMode("", mode));
}

// ─── rmaosSourceModeKey / tryParseRmaosSourceMode round-trip ──

TEST(PBRTextureSet, RMAOSSourceMode_RoundTrip)
{
    RMAOSSourceMode modes[] = {RMAOSSourceMode::PackedTexture, RMAOSSourceMode::SeparateChannels};

    for (auto mode : modes)
    {
        std::string key = rmaosSourceModeKey(mode);
        RMAOSSourceMode parsed;
        EXPECT_TRUE(tryParseRmaosSourceMode(key, parsed));
        EXPECT_EQ(parsed, mode);
    }
}

TEST(PBRTextureSet, RMAOSSourceMode_InvalidKey)
{
    RMAOSSourceMode mode;
    EXPECT_FALSE(tryParseRmaosSourceMode("invalid", mode));
}

// ─── textureMatchModeKey / tryParseTextureMatchMode round-trip ──

TEST(PBRTextureSet, MatchMode_RoundTrip)
{
    TextureMatchMode modes[] = {TextureMatchMode::Auto, TextureMatchMode::Diffuse, TextureMatchMode::Normal};

    for (auto mode : modes)
    {
        std::string key = textureMatchModeKey(mode);
        TextureMatchMode parsed;
        EXPECT_TRUE(tryParseTextureMatchMode(key, parsed));
        EXPECT_EQ(parsed, mode);
    }
}

// ─── generateExportSizeOptions ─────────────────────────────

TEST(PBRTextureSet, ExportSizeOptions_FirstIsOriginal)
{
    auto opts = generateExportSizeOptions(1024, 1024);
    ASSERT_FALSE(opts.empty());
    EXPECT_EQ(opts[0].first, 1024);
    EXPECT_EQ(opts[0].second, 1024);
}

TEST(PBRTextureSet, ExportSizeOptions_ContainsPowerOfTwo)
{
    auto opts = generateExportSizeOptions(2048, 2048);
    bool found512 = false;
    for (auto& [w, h] : opts)
    {
        if (w == 512 && h == 512)
            found512 = true;
    }
    EXPECT_TRUE(found512) << "Expected 512x512 in options for 2048x2048";
}

TEST(PBRTextureSet, ExportSizeOptions_NonSquare)
{
    auto opts = generateExportSizeOptions(2048, 1024);
    ASSERT_FALSE(opts.empty());
    EXPECT_EQ(opts[0].first, 2048);
    EXPECT_EQ(opts[0].second, 1024);
}

// ─── copyEntries ────────────────────────────────────────────

namespace
{
PBRTextureSet makeCopySource()
{
    PBRTextureSet ts;
    ts.name = "DirtSnow";
    ts.matchTexture = "landscape\\dirtsnow";
    ts.features.parallax = true;
    ts.features.fuzz = true;
    ts.params.displacementScale = 0.75f;
    ts.params.fuzzWeight = 0.5f;
    ts.exportCompression[PBRTextureSlot::Normal] = DDSCompressionMode::BC5_Linear;
    ts.exportSize[PBRTextureSlot::RMAOS] = {512, 512};
    ts.slotPathOverrides[PBRTextureSlot::Diffuse] = "textures\\pbr\\custom\\dirtsnow.dds";
    ts.textures[PBRTextureSlot::Diffuse].sourcePath = "D:\\src\\dirtsnow.png";
    ts.textures[PBRTextureSlot::Normal].sourcePath = "D:\\src\\dirtsnow_n.png";
    ts.channelMaps[ChannelMap::Roughness].sourcePath = "D:\\src\\dirtsnow_r.png";
    ts.coatMaps.normalPath = "D:\\src\\dirtsnow_cn.png";
    ts.coatMaps.roughnessPath = "D:\\src\\dirtsnow_cr.png";
    ts.tags = "snow";
    ts.notes = "from source";
    return ts;
}

PBRTextureSet makeCopyTarget()
{
    PBRTextureSet ts;
    ts.name = "DirtSpring";
    ts.matchTexture = "landscape\\dirtspring";
    ts.matchAliases.push_back({"landscape\\dirtspringalias", TextureMatchMode::Auto});
    ts.landscapeEdids.push_back("LandscapeDirtSpring");
    ts.textures[PBRTextureSlot::RMAOS].sourcePath = "D:\\src\\keep_rmaos.png";
    ts.params.displacementScale = 0.1f;
    return ts;
}
} // namespace

TEST(PBRTextureSet, CopyEntries_SettingsOnlyKeepsIdentityAndFiles)
{
    const auto src = makeCopySource();
    auto dst = makeCopyTarget();

    CopyEntriesOptions opts;
    opts.settings = true;
    copyEntries(src, dst, opts);

    EXPECT_FLOAT_EQ(dst.params.displacementScale, 0.75f);
    EXPECT_TRUE(dst.features.fuzz);
    EXPECT_EQ(dst.exportCompression.at(PBRTextureSlot::Normal), DDSCompressionMode::BC5_Linear);
    EXPECT_EQ(dst.exportSize.at(PBRTextureSlot::RMAOS).first, 512);
    EXPECT_EQ(dst.slotPathOverrides.at(PBRTextureSlot::Diffuse), "textures\\pbr\\custom\\dirtsnow.dds");
    // identity and the target's own files are untouched
    EXPECT_EQ(dst.name, "DirtSpring");
    EXPECT_EQ(dst.matchTexture, "landscape\\dirtspring");
    EXPECT_EQ(dst.matchAliases.size(), 1u);
    EXPECT_EQ(dst.landscapeEdids.size(), 1u);
    EXPECT_FALSE(dst.textures.contains(PBRTextureSlot::Diffuse));
    EXPECT_EQ(dst.textures.at(PBRTextureSlot::RMAOS).sourcePath.string(), "D:\\src\\keep_rmaos.png");
}

TEST(PBRTextureSet, CopyEntries_SelectedSlotsOnly)
{
    const auto src = makeCopySource();
    auto dst = makeCopyTarget();

    CopyEntriesOptions opts;
    opts.textureSlots = {PBRTextureSlot::Normal, PBRTextureSlot::Diffuse};
    copyEntries(src, dst, opts);

    EXPECT_EQ(dst.textures.at(PBRTextureSlot::Normal).sourcePath.string(), "D:\\src\\dirtsnow_n.png");
    EXPECT_EQ(dst.textures.at(PBRTextureSlot::Diffuse).sourcePath.string(), "D:\\src\\dirtsnow.png");
    // not selected: the target keeps its own slot and does not gain one the source lacks
    EXPECT_EQ(dst.textures.at(PBRTextureSlot::RMAOS).sourcePath.string(), "D:\\src\\keep_rmaos.png");
    EXPECT_FALSE(dst.textures.contains(PBRTextureSlot::Displacement));
    // settings were not asked for
    EXPECT_FLOAT_EQ(dst.params.displacementScale, 0.1f);
    // channel and coat maps are not part of a slot copy
    EXPECT_TRUE(dst.channelMaps.empty());
    EXPECT_FALSE(dst.coatMaps.valid());
}

TEST(PBRTextureSet, CopyEntries_SelectedEmptySlotClearsTheTarget)
{
    const auto src = makeCopySource();
    auto dst = makeCopyTarget();

    CopyEntriesOptions opts;
    opts.textureSlots = {PBRTextureSlot::RMAOS}; // the source has no RMAOS file
    copyEntries(src, dst, opts);

    EXPECT_FALSE(dst.textures.contains(PBRTextureSlot::RMAOS));
}

TEST(PBRTextureSet, CopyEntries_AllCopiesEverythingButIdentity)
{
    const auto src = makeCopySource();
    auto dst = makeCopyTarget();

    copyEntries(src, dst, allEntries(src));

    EXPECT_FLOAT_EQ(dst.params.displacementScale, 0.75f);
    EXPECT_FLOAT_EQ(dst.params.fuzzWeight, 0.5f);
    EXPECT_TRUE(dst.features.parallax);
    EXPECT_EQ(dst.textures.at(PBRTextureSlot::Diffuse).sourcePath.string(), "D:\\src\\dirtsnow.png");
    EXPECT_EQ(dst.channelMaps.at(ChannelMap::Roughness).sourcePath.string(), "D:\\src\\dirtsnow_r.png");
    EXPECT_TRUE(dst.coatMaps.valid());
    EXPECT_EQ(dst.tags, "snow");
    EXPECT_EQ(dst.notes, "from source");
    // identity stays with the destination
    EXPECT_EQ(dst.name, "DirtSpring");
    EXPECT_EQ(dst.matchTexture, "landscape\\dirtspring");
    EXPECT_EQ(dst.matchAliases.size(), 1u);
    EXPECT_EQ(dst.landscapeEdids.size(), 1u);
}

TEST(PBRTextureSet, CopyEntries_AllSlotsCoversEverySourceSlot)
{
    const auto src = makeCopySource();
    const auto opts = allEntries(src);

    EXPECT_TRUE(opts.settings);
    ASSERT_EQ(opts.textureSlots.size(), 2u);
    EXPECT_TRUE(opts.channelMaps);
    EXPECT_TRUE(opts.coatMaps);
    EXPECT_TRUE(opts.metadata);
}
