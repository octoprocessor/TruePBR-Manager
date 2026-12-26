#include "PBRTextureSet.h"

#include <algorithm>
#include <cstdint>

namespace tpbr
{

const char* slotSuffix(PBRTextureSlot slot)
{
    switch (slot)
    {
    case PBRTextureSlot::Diffuse:
        return ".dds";
    case PBRTextureSlot::Normal:
        return "_n.dds";
    case PBRTextureSlot::Emissive:
        return "_g.dds";
    case PBRTextureSlot::Displacement:
        return "_p.dds";
    case PBRTextureSlot::RMAOS:
        return "_rmaos.dds";
    case PBRTextureSlot::CoatNormalRoughness:
        return "_cnr.dds";
    case PBRTextureSlot::Fuzz:
        return "_f.dds";
    case PBRTextureSlot::Subsurface:
        return "_s.dds";
    case PBRTextureSlot::CoatColor:
        return "_s.dds";
    default:
        return ".dds";
    }
}

const char* slotDisplayName(PBRTextureSlot slot)
{
    switch (slot)
    {
    case PBRTextureSlot::Diffuse:
        return "Albedo (Base Color)";
    case PBRTextureSlot::Normal:
        return "Normal Map";
    case PBRTextureSlot::Emissive:
        return "Emissive / Glow";
    case PBRTextureSlot::Displacement:
        return "Displacement / Height";
    case PBRTextureSlot::RMAOS:
        return "RMAOS (Packed)";
    case PBRTextureSlot::CoatNormalRoughness:
        return "Coat Normal + Roughness";
    case PBRTextureSlot::Fuzz:
        return "Fuzz";
    case PBRTextureSlot::Subsurface:
        return "Subsurface";
    case PBRTextureSlot::CoatColor:
        return "Coat Color + Strength";
    default:
        return "Unknown";
    }
}

DDSCompressionMode defaultCompressionForSlot(PBRTextureSlot slot)
{
    switch (slot)
    {
    case PBRTextureSlot::Diffuse:
    case PBRTextureSlot::Subsurface:
    case PBRTextureSlot::Fuzz:
    case PBRTextureSlot::CoatColor:
        return DDSCompressionMode::BC7_sRGB;

    case PBRTextureSlot::Emissive:
        return DDSCompressionMode::BC6H_UF16;

    case PBRTextureSlot::Displacement:
        return DDSCompressionMode::BC4_Linear;

    case PBRTextureSlot::Normal:
    case PBRTextureSlot::RMAOS:
    case PBRTextureSlot::CoatNormalRoughness:
    default:
        return DDSCompressionMode::BC7_Linear;
    }
}

const char* compressionModeDisplayName(DDSCompressionMode mode)
{
    switch (mode)
    {
    case DDSCompressionMode::BC7_sRGB:
        return "BC7 sRGB";
    case DDSCompressionMode::BC7_Linear:
        return "BC7 Linear";
    case DDSCompressionMode::BC3_sRGB:
        return "BC3 sRGB";
    case DDSCompressionMode::BC3_Linear:
        return "BC3 Linear";
    case DDSCompressionMode::BC6H_UF16:
        return "BC6H UF16";
    case DDSCompressionMode::BC5_Linear:
        return "BC5 Linear (unsigned)";
    case DDSCompressionMode::BC4_Linear:
        return "BC4 Linear";
    case DDSCompressionMode::BC1_sRGB:
        return "BC1 sRGB";
    case DDSCompressionMode::BC1_Linear:
        return "BC1 Linear";
    case DDSCompressionMode::RGBA8_sRGB:
        return "RGBA8 sRGB";
    case DDSCompressionMode::RGBA8_Linear:
        return "RGBA8 Linear";
    default:
        return "BC7 Linear";
    }
}

const char* compressionModeKey(DDSCompressionMode mode)
{
    switch (mode)
    {
    case DDSCompressionMode::BC7_sRGB:
        return "bc7_srgb";
    case DDSCompressionMode::BC7_Linear:
        return "bc7_linear";
    case DDSCompressionMode::BC3_sRGB:
        return "bc3_srgb";
    case DDSCompressionMode::BC3_Linear:
        return "bc3_linear";
    case DDSCompressionMode::BC6H_UF16:
        return "bc6h_uf16";
    case DDSCompressionMode::BC5_Linear:
        return "bc5_linear";
    case DDSCompressionMode::BC4_Linear:
        return "bc4_linear";
    case DDSCompressionMode::BC1_sRGB:
        return "bc1_srgb";
    case DDSCompressionMode::BC1_Linear:
        return "bc1_linear";
    case DDSCompressionMode::RGBA8_sRGB:
        return "rgba8_srgb";
    case DDSCompressionMode::RGBA8_Linear:
        return "rgba8_linear";
    default:
        return "bc7_linear";
    }
}

bool tryParseCompressionMode(const std::string& value, DDSCompressionMode& mode)
{
    if (value == "bc7_srgb")
    {
        mode = DDSCompressionMode::BC7_sRGB;
        return true;
    }
    if (value == "bc7_linear")
    {
        mode = DDSCompressionMode::BC7_Linear;
        return true;
    }
    if (value == "bc3_srgb")
    {
        mode = DDSCompressionMode::BC3_sRGB;
        return true;
    }
    if (value == "bc3_linear")
    {
        mode = DDSCompressionMode::BC3_Linear;
        return true;
    }
    if (value == "bc6h_uf16")
    {
        mode = DDSCompressionMode::BC6H_UF16;
        return true;
    }
    if (value == "bc5_linear")
    {
        mode = DDSCompressionMode::BC5_Linear;
        return true;
    }
    if (value == "bc4_linear")
    {
        mode = DDSCompressionMode::BC4_Linear;
        return true;
    }
    if (value == "bc1_srgb")
    {
        mode = DDSCompressionMode::BC1_sRGB;
        return true;
    }
    if (value == "bc1_linear")
    {
        mode = DDSCompressionMode::BC1_Linear;
        return true;
    }
    if (value == "rgba8_srgb")
    {
        mode = DDSCompressionMode::RGBA8_sRGB;
        return true;
    }
    if (value == "rgba8_linear")
    {
        mode = DDSCompressionMode::RGBA8_Linear;
        return true;
    }

    return false;
}

const char* rmaosSourceModeKey(RMAOSSourceMode mode)
{
    switch (mode)
    {
    case RMAOSSourceMode::PackedTexture:
        return "packed";
    case RMAOSSourceMode::SeparateChannels:
        return "split";
    default:
        return "packed";
    }
}

bool tryParseRmaosSourceMode(const std::string& value, RMAOSSourceMode& mode)
{
    if (value == "packed")
    {
        mode = RMAOSSourceMode::PackedTexture;
        return true;
    }
    if (value == "split")
    {
        mode = RMAOSSourceMode::SeparateChannels;
        return true;
    }

    return false;
}

const char* textureMatchModeKey(TextureMatchMode mode)
{
    switch (mode)
    {
    case TextureMatchMode::Auto:
        return "auto";
    case TextureMatchMode::Diffuse:
        return "diffuse";
    case TextureMatchMode::Normal:
        return "normal";
    default:
        return "auto";
    }
}

const char* textureMatchModeDisplayName(TextureMatchMode mode)
{
    switch (mode)
    {
    case TextureMatchMode::Auto:
        return "Auto";
    case TextureMatchMode::Diffuse:
        return "Match Diffuse";
    case TextureMatchMode::Normal:
        return "Match Normal";
    default:
        return "Auto";
    }
}

bool tryParseTextureMatchMode(const std::string& value, TextureMatchMode& mode)
{
    if (value == "auto")
    {
        mode = TextureMatchMode::Auto;
        return true;
    }
    if (value == "diffuse")
    {
        mode = TextureMatchMode::Diffuse;
        return true;
    }
    if (value == "normal")
    {
        mode = TextureMatchMode::Normal;
        return true;
    }

    return false;
}

std::vector<std::pair<int, int>> generateExportSizeOptions(int nativeWidth, int nativeHeight)
{
    std::vector<std::pair<int, int>> options;

    if (nativeWidth <= 0 || nativeHeight <= 0)
        return options;

    // Always include the original size first
    options.emplace_back(nativeWidth, nativeHeight);

    // Generate scaled variants: x0.25, x0.5, x2, x4
    // Only include sizes where both dimensions are >= 1
    const int scales[] = {4, 2};   // divisors for downscale
    const int upscales[] = {2, 4}; // multipliers for upscale

    for (int div : scales)
    {
        int w = nativeWidth / div;
        int h = nativeHeight / div;
        if (w >= 1 && h >= 1)
        {
            options.emplace_back(w, h);
        }
    }

    for (int mul : upscales)
    {
        int w = nativeWidth * mul;
        int h = nativeHeight * mul;
        // Cap at 8192 (reasonable max for game textures)
        if (w <= 8192 && h <= 8192)
        {
            options.emplace_back(w, h);
        }
    }

    // Sort by total pixel count (ascending)
    std::sort(options.begin(), options.end(), [](const auto& a, const auto& b)
              { return static_cast<int64_t>(a.first) * a.second < static_cast<int64_t>(b.first) * b.second; });

    // The sort puts the smallest first, but this function promises the original size first (see the header), and
    // the size combo labels that entry "(original)". Rotate it back to the front rather than special-casing the sort.
    const auto native = std::find(options.begin(), options.end(), std::pair<int, int>{nativeWidth, nativeHeight});
    if (native != options.end() && native != options.begin())
    {
        std::rotate(options.begin(), native, native + 1);
    }

    return options;
}

const char* coatSourceModeKey(CoatSourceMode mode)
{
    switch (mode)
    {
    case CoatSourceMode::PackedTexture:
        return "packed";
    case CoatSourceMode::SeparateMaps:
        return "separate";
    default:
        return "packed";
    }
}

bool tryParseCoatSourceMode(const std::string& value, CoatSourceMode& mode)
{
    if (value == "packed")
    {
        mode = CoatSourceMode::PackedTexture;
        return true;
    }
    if (value == "separate")
    {
        mode = CoatSourceMode::SeparateMaps;
        return true;
    }

    return false;
}

bool multilayerRequiredByCoat(const PBRFeatureFlags& flags)
{
    // Only the coat keys are read inside the patcher's `multilayer` branch, so only a coat flag
    // may ask for the flag. Fuzz and glint reach the multilayer shader from their own branches,
    // and because the patcher tests `multilayer` first in one if/else-if chain, an entry carrying
    // the flag never reaches them: raising it for fuzz or glint silences both.
    return flags.coatDiffuse || flags.coatParallax || flags.coatNormal;
}

PBRFeatureFlags normaliseFeatureFlags(PBRFeatureFlags flags)
{
    // hair dominates: it owns BACK_LIGHTING, which the coat normal also drives.
    if (flags.hair)
    {
        flags.emissive = false;
        flags.parallax = false;
        flags.subsurface = false;
        flags.subsurfaceFoliage = false;
        flags.multilayer = false;
        flags.coatDiffuse = false;
        flags.coatParallax = false;
        flags.coatNormal = false;
        flags.fuzz = false;
        flags.glint = false;
        return flags;
    }

    // multilayer, glint and fuzz are one else-if chain in the patcher: one shader, one winner.
    if (flags.multilayer)
    {
        flags.glint = false;
        flags.fuzz = false;
        flags.subsurface = false;
        flags.subsurfaceFoliage = false;
    }

    if (flags.fuzz)
    {
        flags.glint = false;
        // fuzz overwrites the multilayer texture slot that the coat normal needs
        flags.coatNormal = false;
    }

    return flags;
}

void copyEntries(const PBRTextureSet& from, PBRTextureSet& to, const CopyEntriesOptions& options)
{
    if (options.settings)
    {
        to.features = from.features;
        to.params = from.params;
        to.exportSize = from.exportSize;
        to.exportCompression = from.exportCompression;
        to.slotPathOverrides = from.slotPathOverrides;
        to.rmaosSourceMode = from.rmaosSourceMode;
        to.coatSourceMode = from.coatSourceMode;
        to.flipNormalG = from.flipNormalG;
        to.flipNormalGAuto = from.flipNormalGAuto;
        to.flipCoatNormalG = from.flipCoatNormalG;
        to.flipCoatNormalGAuto = from.flipCoatNormalGAuto;
    }

    for (const auto slot : options.textureSlots)
    {
        const auto it = from.textures.find(slot);
        if (it == from.textures.end())
            to.textures.erase(slot);
        else
            to.textures[slot] = it->second;
    }

    if (options.channelMaps)
        to.channelMaps = from.channelMaps;

    if (options.coatMaps)
        to.coatMaps = from.coatMaps;

    if (options.metadata)
    {
        to.tags = from.tags;
        to.notes = from.notes;
    }
}

CopyEntriesOptions allEntries(const PBRTextureSet& from)
{
    CopyEntriesOptions options;
    options.settings = true;
    for (const auto& [slot, entry] : from.textures)
        options.textureSlots.push_back(slot);
    options.channelMaps = true;
    options.coatMaps = true;
    options.metadata = true;
    return options;
}

} // namespace tpbr
