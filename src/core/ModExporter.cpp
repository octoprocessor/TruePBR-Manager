#include "ModExporter.h"
#include "ChannelPacker.h"
#include "JsonExporter.h"
#include "LandscapeExporter.h"
#include "utils/DDSUtils.h"
#include "utils/FileUtils.h"
#include "utils/ImageUtils.h"
#include "utils/TextureCache.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <dxgiformat.h>
#include <mutex>
#include <unordered_map>
#include "utils/Log.h"

namespace tpbr
{

namespace fs = std::filesystem;

static std::string sanitizedTextureSetStem(const PBRTextureSet& textureSet)
{
    std::string stem = textureSet.name;
    if (stem.empty())
    {
        stem = fs::path(textureSet.matchTexture).stem().string();
    }

    for (char& ch : stem)
    {
        switch (ch)
        {
        case '<':
        case '>':
        case ':':
        case '"':
        case '/':
        case '\\':
        case '|':
        case '?':
        case '*':
            ch = '_';
            break;
        default:
            break;
        }
    }

    if (stem.empty())
    {
        stem = "texture_set";
    }

    return stem;
}

enum class ExportAlphaMode
{
    Opaque,
    Transparent,
};

static DDSCompressionMode exportCompressionForSlot(const PBRTextureSet& textureSet, PBRTextureSlot slot)
{
    auto it = textureSet.exportCompression.find(slot);
    if (it != textureSet.exportCompression.end())
    {
        return it->second;
    }

    return defaultCompressionForSlot(slot);
}

static bool loadTextureRGBA(const fs::path& sourcePath, int& width, int& height, std::vector<uint8_t>& rgbaPixels)
{
    // Go through the shared cache: an export that follows a preview (or a second export of the same
    // set) then reuses the decoded pixels instead of decompressing an 8K map again.
    const auto cached = TextureCache::instance().get(sourcePath);
    if (cached && !cached->rgbaPixels.empty())
    {
        width = cached->width;
        height = cached->height;
        rgbaPixels = cached->rgbaPixels;
        return true;
    }
    return false;
}

static ExportAlphaMode analyzeAlphaMode(const std::vector<uint8_t>& rgbaPixels)
{
    for (size_t i = 3; i < rgbaPixels.size(); i += 4)
    {
        if (rgbaPixels[i] != 255)
        {
            return ExportAlphaMode::Transparent;
        }
    }

    return ExportAlphaMode::Opaque;
}

// ─── Normal-map G flip bookkeeping ─────────────────────────
//
// A G-flipped normal map is a deterministic function of its source, so the ordinary mtime test is
// valid once it has been written. But the test alone cannot tell whether the *current* output was
// produced with the flip enabled, so a freshly enabled flip would be skipped and the unflipped file
// left in place. Record what was actually written, per output path, for the lifetime of the process.

namespace
{

struct FlipRecord
{
    long long sourceTicks = 0;
    bool flipped = false;
};

std::mutex g_flipMutex;
std::unordered_map<std::string, FlipRecord> g_flipRecords;

long long fileTicks(const fs::path& path)
{
    std::error_code ec;
    const auto t = fs::last_write_time(path, ec);
    if (ec)
        return 0;
    return static_cast<long long>(t.time_since_epoch().count());
}

void recordFlip(const fs::path& outputPath, const fs::path& sourcePath, bool flipped)
{
    std::lock_guard<std::mutex> lock(g_flipMutex);
    g_flipRecords[outputPath.string()] = FlipRecord{fileTicks(sourcePath), flipped};
}

bool flipMatches(const fs::path& outputPath, const fs::path& sourcePath, bool flipped)
{
    std::lock_guard<std::mutex> lock(g_flipMutex);
    auto it = g_flipRecords.find(outputPath.string());
    if (it == g_flipRecords.end())
        return false;
    return it->second.flipped == flipped && it->second.sourceTicks == fileTicks(sourcePath);
}

} // namespace

static bool isBC1CompatibleSlot(PBRTextureSlot slot)
{
    switch (slot)
    {
    case PBRTextureSlot::Diffuse:
    case PBRTextureSlot::Subsurface:
    case PBRTextureSlot::Fuzz:
    case PBRTextureSlot::CoatColor:
    case PBRTextureSlot::RMAOS:
        return true;
    default:
        return false;
    }
}

static DDSCompressionMode fallbackCompressedMode(PBRTextureSlot slot, DDSCompressionMode compressionMode)
{
    switch (compressionMode)
    {
    case DDSCompressionMode::RGBA8_sRGB:
        return (slot == PBRTextureSlot::Subsurface || slot == PBRTextureSlot::Fuzz) ? DDSCompressionMode::BC3_sRGB
                                                                                    : DDSCompressionMode::BC7_sRGB;
    case DDSCompressionMode::RGBA8_Linear:
        return slot == PBRTextureSlot::Displacement ? DDSCompressionMode::BC4_Linear : DDSCompressionMode::BC7_Linear;
    default:
        return compressionMode;
    }
}

static DDSCompressionMode validateCompressionModeForAlpha(PBRTextureSlot slot, DDSCompressionMode compressionMode,
                                                          ExportAlphaMode alphaMode)
{
    compressionMode = fallbackCompressedMode(slot, compressionMode);

    if (alphaMode == ExportAlphaMode::Transparent)
    {
        if (compressionMode == DDSCompressionMode::BC1_sRGB)
        {
            spdlog::warn("Export: BC1 sRGB is not valid for textures with real alpha, falling back to BC7 sRGB");
            return (slot == PBRTextureSlot::Subsurface || slot == PBRTextureSlot::Fuzz) ? DDSCompressionMode::BC3_sRGB
                                                                                        : DDSCompressionMode::BC7_sRGB;
        }
        if (compressionMode == DDSCompressionMode::BC1_Linear)
        {
            spdlog::warn("Export: BC1 Linear is not valid for textures with real alpha, falling back to BC7 Linear");
            return DDSCompressionMode::BC7_Linear;
        }
    }

    if (!isBC1CompatibleSlot(slot))
    {
        if (compressionMode == DDSCompressionMode::BC1_sRGB)
        {
            return DDSCompressionMode::BC7_sRGB;
        }
        if (compressionMode == DDSCompressionMode::BC1_Linear)
        {
            return DDSCompressionMode::BC7_Linear;
        }
    }

    return compressionMode;
}

static bool ddsFormatMatchesCompressionMode(uint32_t dxgiFormatValue, DDSCompressionMode compressionMode)
{
    const auto dxgiFormat = static_cast<DXGI_FORMAT>(dxgiFormatValue);

    switch (compressionMode)
    {
    case DDSCompressionMode::BC7_sRGB:
        return dxgiFormat == DXGI_FORMAT_BC7_UNORM_SRGB;
    case DDSCompressionMode::BC7_Linear:
        return dxgiFormat == DXGI_FORMAT_BC7_UNORM;
    case DDSCompressionMode::BC3_sRGB:
        return dxgiFormat == DXGI_FORMAT_BC3_UNORM_SRGB;
    case DDSCompressionMode::BC3_Linear:
        return dxgiFormat == DXGI_FORMAT_BC3_UNORM;
    case DDSCompressionMode::BC6H_UF16:
        return dxgiFormat == DXGI_FORMAT_BC6H_UF16;
    case DDSCompressionMode::BC5_Linear:
        return dxgiFormat == DXGI_FORMAT_BC5_UNORM;
    case DDSCompressionMode::BC4_Linear:
        return dxgiFormat == DXGI_FORMAT_BC4_UNORM;
    case DDSCompressionMode::BC1_sRGB:
        return dxgiFormat == DXGI_FORMAT_BC1_UNORM_SRGB;
    case DDSCompressionMode::BC1_Linear:
        return dxgiFormat == DXGI_FORMAT_BC1_UNORM;
    case DDSCompressionMode::RGBA8_sRGB:
        return dxgiFormat == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    case DDSCompressionMode::RGBA8_Linear:
        return dxgiFormat == DXGI_FORMAT_R8G8B8A8_UNORM;
    }

    return false;
}

static bool saveTextureWithCompression(const fs::path& outputPath, PBRTextureSlot slot, int width, int height,
                                       const std::vector<uint8_t>& rgbaPixels, DDSCompressionMode compressionMode)
{
    const DDSCompressionMode effectiveMode =
        validateCompressionModeForAlpha(slot, compressionMode, analyzeAlphaMode(rgbaPixels));

    switch (effectiveMode)
    {
    case DDSCompressionMode::BC7_sRGB:
        return DDSUtils::saveDDS_BC7(outputPath, width, height, rgbaPixels.data(), true);
    case DDSCompressionMode::BC7_Linear:
        return DDSUtils::saveDDS_BC7(outputPath, width, height, rgbaPixels.data(), false);
    case DDSCompressionMode::BC3_sRGB:
        return DDSUtils::saveDDS_BC3(outputPath, width, height, rgbaPixels.data(), true);
    case DDSCompressionMode::BC3_Linear:
        return DDSUtils::saveDDS_BC3(outputPath, width, height, rgbaPixels.data(), false);
    case DDSCompressionMode::BC6H_UF16:
        return DDSUtils::saveDDS_BC6H(outputPath, width, height, rgbaPixels.data());
    case DDSCompressionMode::BC5_Linear:
        return DDSUtils::saveDDS_BC5(outputPath, width, height, rgbaPixels.data());
    case DDSCompressionMode::BC4_Linear:
    {
        const size_t pixelCount = static_cast<size_t>(width) * height;
        std::vector<uint8_t> rChannel(pixelCount);
        for (size_t i = 0; i < pixelCount; ++i)
        {
            rChannel[i] = rgbaPixels[i * 4];
        }
        return DDSUtils::saveDDS_BC4(outputPath, width, height, rChannel.data());
    }
    case DDSCompressionMode::BC1_sRGB:
        return DDSUtils::saveDDS_BC1(outputPath, width, height, rgbaPixels.data(), true);
    case DDSCompressionMode::BC1_Linear:
        return DDSUtils::saveDDS_BC1(outputPath, width, height, rgbaPixels.data(), false);
    case DDSCompressionMode::RGBA8_sRGB:
    case DDSCompressionMode::RGBA8_Linear:
        break;
    }

    return false;
}

// Two sets that export the same map bytes are one authored map under two names. The game resolves a
// texture by path, so both files have to exist; what must not drift is the SOURCE. Record the pairs
// at export so the sharing can be written into the project instead of being rediscovered by hash.
static std::string exportedContentKey(const fs::path& path)
{
    std::error_code ec;
    const auto size = fs::file_size(path, ec);
    if (ec)
        return {};
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return {};

    uint64_t hash = 1469598103934665603ULL;
    std::vector<char> buf(1 << 16);
    while (in)
    {
        in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
        for (std::streamsize i = 0; i < in.gcount(); ++i)
        {
            hash ^= static_cast<unsigned char>(buf[static_cast<size_t>(i)]);
            hash *= 1099511628211ULL;
        }
    }

    char hex[32] = {};
    std::snprintf(hex, sizeof(hex), "%016llx", static_cast<unsigned long long>(hash));
    return std::string(hex) + ":" + std::to_string(size);
}

// Groups the exported DDS files by content and reports every group that spans more than one basename.
// Writes <outputModFolder>.shared_maps.txt beside the mod folder (never inside it) and logs one line
// per group. Returns the number of groups found.
static int reportSharedExports(const Project& project)
{
    const auto texturesDir = project.outputModFolder / "textures";
    std::error_code ec;
    if (!fs::is_directory(texturesDir, ec))
        return 0;

    std::unordered_map<std::string, std::vector<std::string>> byContent;
    for (auto it = fs::recursive_directory_iterator(texturesDir, ec); !ec && it != fs::recursive_directory_iterator();
         it.increment(ec))
    {
        if (!it->is_regular_file(ec))
            continue;
        if (it->path().extension() != ".dds")
            continue;
        const auto key = exportedContentKey(it->path());
        if (key.empty())
            continue;
        byContent[key].push_back(fs::relative(it->path(), texturesDir, ec).generic_string());
    }

    std::vector<std::pair<std::string, std::vector<std::string>>> shared;
    for (auto& [key, files] : byContent)
    {
        if (files.size() < 2)
            continue;
        auto names = std::set<std::string>();
        for (const auto& f : files)
            names.insert(fs::path(f).filename().string());
        if (names.size() < 2)
            continue; // the same basename in two folders is one set, not two
        std::sort(files.begin(), files.end());
        shared.emplace_back(key, files);
    }
    if (shared.empty())
        return 0;

    std::sort(shared.begin(), shared.end(),
              [](const auto& a, const auto& b) { return a.second.front() < b.second.front(); });

    auto reportPath = project.outputModFolder;
    reportPath += ".shared_maps.txt";
    std::ofstream out(reportPath, std::ios::binary);
    out << "content_key	file\n";
    for (const auto& [key, files] : shared)
    {
        for (const auto& f : files)
            out << key << "\t" << f << "\n";
        std::string list;
        for (const auto& f : files)
        {
            if (!list.empty())
                list += ", ";
            list += fs::path(f).filename().string();
        }
        spdlog::warn("ModExporter: {} map(s) share one content hash and can share one source: {}",
                     files.size(), list);
    }
    out.close();
    spdlog::warn("ModExporter: {} shared-map group(s) recorded in {}", shared.size(), reportPath.string());
    return static_cast<int>(shared.size());
}

fs::path ModExporter::buildOutputPath(const fs::path& modFolder, const PBRTextureSet& textureSet, PBRTextureSlot slot)
{
    // If a slot path override exists, use it directly.
    auto overrideIt = textureSet.slotPathOverrides.find(slot);
    if (overrideIt != textureSet.slotPathOverrides.end() && !overrideIt->second.empty())
    {
        return modFolder / fs::path(overrideIt->second);
    }

    // PBR textures go under textures/pbr/<original_parent>/<texture_set_name><suffix>
    fs::path relative = fs::path("textures") / "pbr" / fs::path(textureSet.matchTexture);
    std::string filename = sanitizedTextureSetStem(textureSet) + slotSuffix(slot);
    return modFolder / relative.parent_path() / filename;
}

/// Nearest-neighbor resize for RGBA pixel data.
static void resizeRGBA(const std::vector<uint8_t>& src, int srcW, int srcH, std::vector<uint8_t>& dst, int dstW,
                       int dstH)
{
    dst.resize(static_cast<size_t>(dstW) * dstH * 4);
    for (int y = 0; y < dstH; ++y)
    {
        int srcY = y * srcH / dstH;
        for (int x = 0; x < dstW; ++x)
        {
            int srcX = x * srcW / dstW;
            size_t srcIdx = (static_cast<size_t>(srcY) * srcW + srcX) * 4;
            size_t dstIdx = (static_cast<size_t>(y) * dstW + x) * 4;
            dst[dstIdx + 0] = src[srcIdx + 0];
            dst[dstIdx + 1] = src[srcIdx + 1];
            dst[dstIdx + 2] = src[srcIdx + 2];
            dst[dstIdx + 3] = src[srcIdx + 3];
        }
    }
}

/// Check whether the output DDS is up-to-date with the source file and
/// matches the desired compression format and dimensions.
static bool isOutputUpToDate(const fs::path& sourcePath, const fs::path& outputPath, DDSCompressionMode compressionMode,
                             int targetWidth, int targetHeight)
{
    std::error_code ec;
    if (!fs::exists(outputPath, ec))
        return false;

    // Output must be at least as new as the source
    auto srcTime = fs::last_write_time(sourcePath, ec);
    if (ec)
        return false;
    auto outTime = fs::last_write_time(outputPath, ec);
    if (ec)
        return false;
    if (outTime < srcTime)
        return false;

    // Check that the output DDS format matches
    DDSUtils::DDSInfo info;
    if (!DDSUtils::getDDSInfo(outputPath, info))
        return false;

    if (!ddsFormatMatchesCompressionMode(info.dxgiFormat, compressionMode))
        return false;

    // A mip-0-only output is stale: compressAndSave always builds a full mip chain, so one without
    // was written by an older build and would otherwise be skipped forever by the up-to-date check.
    if (info.mipLevels <= 1 && (info.width > 1 || info.height > 1))
        return false;

    // Check dimensions if a specific export size was requested
    if (targetWidth > 0 && targetHeight > 0)
    {
        if (static_cast<int>(info.width) != targetWidth || static_cast<int>(info.height) != targetHeight)
            return false;
    }

    return true;
}

/// Export a single texture to DDS. If the source is already DDS, copy as-is.
/// If the source is PNG/TGA/BMP, convert to the appropriate DDS format for the slot.
static bool exportSingleTexture(const TextureEntry& entry, const fs::path& outputPath,
                                DDSCompressionMode compressionMode, int targetWidth = 0, int targetHeight = 0)
{
    fs::create_directories(outputPath.parent_path());

    if (FileUtils::getExtensionLower(entry.sourcePath) == ".dds")
    {
        DDSUtils::DDSInfo info;
        if (targetWidth <= 0 && targetHeight <= 0 && DDSUtils::getDDSInfo(entry.sourcePath, info) &&
            info.mipLevels > 1 && ddsFormatMatchesCompressionMode(info.dxgiFormat, compressionMode))
        {
            spdlog::info("ModExporter: copying DDS without re-encoding {} -> {}", entry.sourcePath.string(),
                         outputPath.string());
            return DDSUtils::copyDDS(entry.sourcePath, outputPath);
        }
    }

    int width = 0;
    int height = 0;
    std::vector<uint8_t> rgbaPixels;
    if (!loadTextureRGBA(entry.sourcePath, width, height, rgbaPixels))
    {
        spdlog::error("ModExporter: failed to load {}", entry.sourcePath.string());
        return false;
    }

    // Resize if a target size is specified and differs from the loaded size
    if (targetWidth > 0 && targetHeight > 0 && (targetWidth != width || targetHeight != height))
    {
        spdlog::info("ModExporter: resizing {} from {}x{} to {}x{}", entry.sourcePath.filename().string(), width,
                     height, targetWidth, targetHeight);
        std::vector<uint8_t> resized;
        resizeRGBA(rgbaPixels, width, height, resized, targetWidth, targetHeight);
        rgbaPixels = std::move(resized);
        width = targetWidth;
        height = targetHeight;
    }

    return saveTextureWithCompression(outputPath, entry.slot, width, height, rgbaPixels, compressionMode);
}

bool ModExporter::exportTextures(const PBRTextureSet& textureSet, const fs::path& modFolder)
{
    bool allOk = true;

    // The feature flag is the authority, not the presence of a file. A map can sit in the set for
    // reference while its feature is off, and it must then neither be written nor implied by the
    // JSON. Fuzz and the coat pair can share a slot and Subsurface and Coat Colour can share one,
    // so which of them reaches disk is decided here, by the flags.
    const auto featureAllowsSlot = [&textureSet](PBRTextureSlot slot) -> bool
    {
        const auto& f = textureSet.features;
        switch (slot)
        {
        case PBRTextureSlot::Displacement:
            return f.parallax;
        case PBRTextureSlot::Emissive:
            return f.emissive;
        case PBRTextureSlot::Fuzz:
            return f.fuzz;
        case PBRTextureSlot::Subsurface:
            return f.subsurface || f.subsurfaceFoliage;
        case PBRTextureSlot::CoatColor:
            return f.coatDiffuse;
        case PBRTextureSlot::CoatNormalRoughness:
            // The same slot carries fuzz's _f.dds, so either feature justifies writing it.
            return f.coatNormal || f.fuzz;
        default:
            return true; // Albedo, Normal and RMAOS are the PBR baseline
        }
    };

    for (const auto& [slot, entry] : textureSet.textures)
    {
        if (slot == PBRTextureSlot::RMAOS && textureSet.rmaosSourceMode == RMAOSSourceMode::SeparateChannels)
        {
            continue;
        }

        if (!featureAllowsSlot(slot))
        {
            spdlog::info("ModExporter: skipping {} -- its feature is off", slotDisplayName(slot));
            continue;
        }

        auto outPath = buildOutputPath(modFolder, textureSet, slot);
        auto compressionMode = exportCompressionForSlot(textureSet, slot);

        if (!fs::exists(entry.sourcePath))
        {
            spdlog::warn("ModExporter: source missing: {}", entry.sourcePath.string());
            allOk = false;
            continue;
        }

        // Check for export size override
        int targetW = 0, targetH = 0;
        auto sizeIt = textureSet.exportSize.find(slot);
        if (sizeIt != textureSet.exportSize.end())
        {
            targetW = sizeIt->second.first;
            targetH = sizeIt->second.second;
        }

        // Skip export if output is already up-to-date.
        // For a G-flipped normal map the deterministic result is not enough on its own: a flip that
        // was just switched on would be skipped and leave the old, unflipped file behind, so require
        // a record that this exact source was already written with the same flip state.
        const bool flipG = (slot == PBRTextureSlot::Normal && textureSet.flipNormalG);
        const bool invertAll = entry.invertLinear;
        const bool isFlippedNormal = flipG;
        const bool flipIsKnown = !isFlippedNormal || flipMatches(outPath, entry.sourcePath, true);
        if (!invertAll && flipIsKnown &&
            isOutputUpToDate(entry.sourcePath, outPath, compressionMode, targetW, targetH))
        {
            spdlog::info("ModExporter: skipping unchanged {}", outPath.filename().string());
            continue;
        }

        // Two per-texture transforms need their own write: flipping the normal's G channel for a
        // DirectX/OpenGL conversion, and inverting every channel linearly for a mask or a height map.
        if (flipG || invertAll)
        {
            fs::create_directories(outPath.parent_path());
            int width = 0, height = 0;
            std::vector<uint8_t> rgbaPixels;
            if (!loadTextureRGBA(entry.sourcePath, width, height, rgbaPixels))
            {
                spdlog::error("ModExporter: failed to load {}", entry.sourcePath.string());
                allOk = false;
                continue;
            }

            const int count = width * height;
            if (flipG)
            {
                for (int i = 0; i < count; ++i)
                    rgbaPixels[i * 4 + 1] = 255 - rgbaPixels[i * 4 + 1];
            }
            if (invertAll)
            {
                for (size_t i = 0; i < rgbaPixels.size(); ++i)
                    rgbaPixels[i] = static_cast<uint8_t>(255 - rgbaPixels[i]);
            }

            // Resize if needed
            if (targetW > 0 && targetH > 0 && (targetW != width || targetH != height))
            {
                std::vector<uint8_t> resized;
                resizeRGBA(rgbaPixels, width, height, resized, targetW, targetH);
                rgbaPixels = std::move(resized);
                width = targetW;
                height = targetH;
            }

            if (!saveTextureWithCompression(outPath, entry.slot, width, height, rgbaPixels, compressionMode))
            {
                spdlog::error("ModExporter: failed to export {} -> {}", entry.sourcePath.string(), outPath.string());
                allOk = false;
            }
            else
            {
                if (flipG)
                    recordFlip(outPath, entry.sourcePath, true);
                spdlog::info("ModExporter: exported {}{}{}", outPath.string(), flipG ? " (G flipped)" : "",
                             invertAll ? " (inverted)" : "");
            }
            continue;
        }

        // A non-flipped normal written by this build means a later flip must be honoured.
        if (slot == PBRTextureSlot::Normal)
        {
            recordFlip(outPath, entry.sourcePath, false);
        }

        if (!exportSingleTexture(entry, outPath, compressionMode, targetW, targetH))
        {
            spdlog::error("ModExporter: failed to export {} -> {}", entry.sourcePath.string(), outPath.string());
            allOk = false;
        }
        else
        {
            spdlog::info("ModExporter: exported {}", outPath.string());
        }
    }

    // ─── Coat normal + roughness from two files ───
    // In SeparateMaps mode the coat normal and the coat roughness arrive as two files, so the
    // packdown into the single _cnr PGPatcher expects happens here: coat normal in RGB with its
    // own alpha dropped (the roughness lives in its own file in this mode), roughness in A.
    if (textureSet.coatSourceMode == CoatSourceMode::SeparateMaps && textureSet.coatMaps.valid() &&
        (textureSet.features.coatNormal || textureSet.features.fuzz))
    {
        const auto outPath = buildOutputPath(modFolder, textureSet, PBRTextureSlot::CoatNormalRoughness);
        const auto compIt = textureSet.exportCompression.find(PBRTextureSlot::CoatNormalRoughness);
        const auto compression = compIt != textureSet.exportCompression.end()
                                     ? compIt->second
                                     : defaultCompressionForSlot(PBRTextureSlot::CoatNormalRoughness);

        int nw = 0, nh = 0;
        std::vector<uint8_t> normalPixels;
        int rw = 0, rh = 0;
        std::vector<uint8_t> roughPixels;
        if (!loadTextureRGBA(textureSet.coatMaps.normalPath, nw, nh, normalPixels))
        {
            spdlog::error("ModExporter: failed to load coat normal {}", textureSet.coatMaps.normalPath.string());
            allOk = false;
        }
        else if (!loadTextureRGBA(textureSet.coatMaps.roughnessPath, rw, rh, roughPixels))
        {
            spdlog::error("ModExporter: failed to load coat roughness {}",
                          textureSet.coatMaps.roughnessPath.string());
            allOk = false;
        }
        else
        {
            if (rw != nw || rh != nh)
            {
                std::vector<uint8_t> resized;
                resizeRGBA(roughPixels, rw, rh, resized, nw, nh);
                roughPixels = std::move(resized);
                rw = nw;
                rh = nh;
            }

            const size_t count = static_cast<size_t>(nw) * nh;
            for (size_t i = 0; i < count; ++i)
            {
                normalPixels[i * 4 + 3] = roughPixels[i * 4 + 0]; // roughness from R
            }

            fs::create_directories(outPath.parent_path());
            if (!saveTextureWithCompression(outPath, PBRTextureSlot::CoatNormalRoughness, nw, nh, normalPixels,
                                            compression))
            {
                spdlog::error("ModExporter: failed to export coat maps -> {}", outPath.string());
                allOk = false;
            }
            else
            {
                spdlog::info("ModExporter: exported {} (coat normal + roughness packed, alpha from roughness)",
                             outPath.string());
            }
        }
    }

    if (textureSet.rmaosSourceMode == RMAOSSourceMode::SeparateChannels && !textureSet.channelMaps.empty())
    {
        std::map<ChannelMap, fs::path> channelPaths;
        for (const auto& [channel, entry] : textureSet.channelMaps)
        {
            if (!entry.sourcePath.empty())
            {
                channelPaths[channel] = entry.sourcePath;
            }
        }

        if (channelPaths.empty())
        {
            return allOk;
        }

        auto rmaosPath = buildOutputPath(modFolder, textureSet, PBRTextureSlot::RMAOS);
        auto compressionMode = exportCompressionForSlot(textureSet, PBRTextureSlot::RMAOS);

        int rmaosTargetW = 0, rmaosTargetH = 0;
        auto rmaosSizeIt = textureSet.exportSize.find(PBRTextureSlot::RMAOS);
        if (rmaosSizeIt != textureSet.exportSize.end())
        {
            rmaosTargetW = rmaosSizeIt->second.first;
            rmaosTargetH = rmaosSizeIt->second.second;
        }

        // Skip RMAOS packing if output is up-to-date with all channel sources
        bool rmaosUpToDate = false;
        if (fs::exists(rmaosPath))
        {
            std::error_code ec;
            auto outTime = fs::last_write_time(rmaosPath, ec);
            if (!ec)
            {
                rmaosUpToDate = true;
                for (const auto& [ch, chPath] : channelPaths)
                {
                    auto srcTime = fs::last_write_time(chPath, ec);
                    if (ec || outTime < srcTime)
                    {
                        rmaosUpToDate = false;
                        break;
                    }
                }
                if (rmaosUpToDate)
                {
                    DDSUtils::DDSInfo rmaosInfo;
                    if (!DDSUtils::getDDSInfo(rmaosPath, rmaosInfo) ||
                        !ddsFormatMatchesCompressionMode(rmaosInfo.dxgiFormat, compressionMode))
                    {
                        rmaosUpToDate = false;
                    }
                }
            }
        }

        if (rmaosUpToDate)
        {
            spdlog::info("ModExporter: skipping unchanged {}", rmaosPath.filename().string());
        }
        else if (!ChannelPacker::packRMAOS(channelPaths, rmaosPath, compressionMode, rmaosTargetW, rmaosTargetH))
        {
            spdlog::error("ModExporter: RMAOS packing failed for {}", textureSet.name);
            allOk = false;
        }
    }

    return allOk;
}

bool ModExporter::exportMod(const Project& project, ExportProgressCallback progress)
{
    if (project.outputModFolder.empty())
    {
        spdlog::error("ModExporter: no output mod folder set");
        return false;
    }

    spdlog::info("ModExporter: exporting to {}", project.outputModFolder.string());

    // Count total steps: each texture set counts as one step, plus JSON + landscape
    int totalSteps = static_cast<int>(project.textureSets.size()) + 2;
    int currentStep = 0;
    bool cancelled = false;

    bool allOk = true;

    // Export textures for each set
    for (const auto& ts : project.textureSets)
    {
        if (progress && !progress(currentStep, totalSteps, ts.name))
        {
            cancelled = true;
            break;
        }

        if (!exportTextures(ts, project.outputModFolder))
        {
            allOk = false;
        }
        ++currentStep;
    }

    if (cancelled)
    {
        spdlog::warn("ModExporter: export cancelled by user");
        return false;
    }

    // Export PGPatcher JSON
    if (progress && !progress(currentStep, totalSteps, "PGPatcher JSON"))
    {
        spdlog::warn("ModExporter: export cancelled by user");
        return false;
    }
    if (!JsonExporter::exportPGPatcherJson(project, project.outputModFolder))
    {
        allOk = false;
    }
    ++currentStep;

    // Export Landscape PBRTextureSets JSONs (for sets that have landscapeEdids)
    if (progress && !progress(currentStep, totalSteps, "Landscape JSON"))
    {
        spdlog::warn("ModExporter: export cancelled by user");
        return false;
    }
    if (!LandscapeExporter::exportLandscapeJsons(project))
    {
        allOk = false;
    }
    ++currentStep;

    if (progress)
        progress(totalSteps, totalSteps, "");

    reportSharedExports(project);

    if (allOk)
    {
        spdlog::info("ModExporter: export complete (all OK)");
    }
    else
    {
        spdlog::warn("ModExporter: export complete with some errors");
    }

    return allOk;
}

} // namespace tpbr
