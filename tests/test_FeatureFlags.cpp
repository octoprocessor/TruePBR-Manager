#include "core/PBRTextureSet.h"

#include <gtest/gtest.h>

using namespace tpbr;

// The rules under test come from PGPatcher's patcher (PatcherMeshShaderTruePBR.cpp), not from taste:
// multilayer/glint/fuzz are one else-if chain, hair and coat_normal both drive BACK_LIGHTING, and
// fuzz writes the same texture slot the coat normal needs.

TEST(FeatureFlags, HairClearsEverything)
{
    PBRFeatureFlags f;
    f.hair = true;
    f.emissive = f.parallax = f.subsurface = f.subsurfaceFoliage = f.multilayer = true;
    f.coatNormal = f.coatDiffuse = f.coatParallax = f.fuzz = f.glint = true;

    const auto n = normaliseFeatureFlags(f);
    EXPECT_TRUE(n.hair);
    EXPECT_FALSE(n.emissive);
    EXPECT_FALSE(n.parallax);
    EXPECT_FALSE(n.subsurface);
    EXPECT_FALSE(n.subsurfaceFoliage);
    EXPECT_FALSE(n.multilayer);
    EXPECT_FALSE(n.coatNormal);
    EXPECT_FALSE(n.coatDiffuse);
    EXPECT_FALSE(n.coatParallax);
    EXPECT_FALSE(n.fuzz);
    EXPECT_FALSE(n.glint);
}

TEST(FeatureFlags, MultilayerClearsGlintFuzzSubsurfaceAndFoliage)
{
    PBRFeatureFlags f;
    f.multilayer = true;
    f.glint = f.fuzz = f.subsurface = f.subsurfaceFoliage = true;

    const auto n = normaliseFeatureFlags(f);
    EXPECT_TRUE(n.multilayer);
    EXPECT_FALSE(n.glint);
    EXPECT_FALSE(n.fuzz);
    EXPECT_FALSE(n.subsurface);
    EXPECT_FALSE(n.subsurfaceFoliage);
}

// Multilayer is the only feature that clears subsurface; the coat keys survive it, because the coat
// is what multilayer exists for.
TEST(FeatureFlags, MultilayerKeepsTheCoatKeys)
{
    PBRFeatureFlags f;
    f.multilayer = true;
    f.coatNormal = f.coatDiffuse = f.coatParallax = true;

    const auto n = normaliseFeatureFlags(f);
    EXPECT_TRUE(n.coatNormal);
    EXPECT_TRUE(n.coatDiffuse);
    EXPECT_TRUE(n.coatParallax);
}

TEST(FeatureFlags, FuzzClearsGlintAndCoatNormal)
{
    PBRFeatureFlags f;
    f.fuzz = true;
    f.glint = true;
    f.coatNormal = true;

    const auto n = normaliseFeatureFlags(f);
    EXPECT_TRUE(n.fuzz);
    EXPECT_FALSE(n.glint);
    EXPECT_FALSE(n.coatNormal);
}

// Fuzz without a coat normal leaves the rest of the set alone.
TEST(FeatureFlags, FuzzKeepsUnrelatedFeatures)
{
    PBRFeatureFlags f;
    f.fuzz = true;
    f.emissive = true;
    f.parallax = true;

    const auto n = normaliseFeatureFlags(f);
    EXPECT_TRUE(n.fuzz);
    EXPECT_TRUE(n.emissive);
    EXPECT_TRUE(n.parallax);
}

TEST(FeatureFlags, GlintAloneIsKept)
{
    PBRFeatureFlags f;
    f.glint = true;

    const auto n = normaliseFeatureFlags(f);
    EXPECT_TRUE(n.glint);
}

// An empty set must stay empty: normalisation may not invent a feature.
TEST(FeatureFlags, EmptyStaysEmpty)
{
    const auto n = normaliseFeatureFlags(PBRFeatureFlags{});
    EXPECT_FALSE(n.emissive);
    EXPECT_FALSE(n.parallax);
    EXPECT_FALSE(n.subsurface);
    EXPECT_FALSE(n.subsurfaceFoliage);
    EXPECT_FALSE(n.multilayer);
    EXPECT_FALSE(n.coatNormal);
    EXPECT_FALSE(n.coatDiffuse);
    EXPECT_FALSE(n.coatParallax);
    EXPECT_FALSE(n.fuzz);
    EXPECT_FALSE(n.glint);
    EXPECT_FALSE(n.hair);
}

// Normalisation has to be idempotent, because the panel re-runs it on every toggle.
TEST(FeatureFlags, NormalisationIsIdempotent)
{
    PBRFeatureFlags f;
    f.multilayer = true;
    f.glint = true;
    f.fuzz = true;
    f.subsurface = true;

    const auto once = normaliseFeatureFlags(f);
    const auto twice = normaliseFeatureFlags(once);
    EXPECT_EQ(once.multilayer, twice.multilayer);
    EXPECT_EQ(once.glint, twice.glint);
    EXPECT_EQ(once.fuzz, twice.fuzz);
    EXPECT_EQ(once.subsurface, twice.subsurface);
}

// The default displacement is the value the user asked for, and it must not drift back.
TEST(PBRParameters, DisplacementDefaultIsHalf)
{
    PBRParameters p;
    EXPECT_FLOAT_EQ(p.displacementScale, 0.5f);
}

// Specular keeps its historical default until real specular data exists; applyAutoDefaults raises it.
TEST(PBRParameters, SpecularDefaultStaysUntilData)
{
    PBRParameters p;
    EXPECT_FLOAT_EQ(p.specularLevel, 0.04f);
}

// Multilayer exists for the coat keys. PatcherMeshShaderTruePBR.cpp tests `multilayer` first
// in an else-if chain ahead of glint and fuzz (:871, :929, :963), so an entry carrying the flag
// never has its glint or fuzz parameters read -- the flag switches those features off, it does
// not accompany them. Regression: the panel used to raise it whenever glint was ticked.
TEST(AutoDefaults, GlintDoesNotRequireMultilayer)
{
    PBRFeatureFlags f;
    f.glint = true;

    EXPECT_FALSE(multilayerRequiredByCoat(f));
}

TEST(AutoDefaults, FuzzDoesNotRequireMultilayer)
{
    PBRFeatureFlags f;
    f.fuzz = true;

    EXPECT_FALSE(multilayerRequiredByCoat(f));
}

// Each of the three coat flags on its own requires the flag, because it is what makes the
// patcher read the coat values.
TEST(AutoDefaults, EachCoatFlagRequiresMultilayer)
{
    PBRFeatureFlags coatDiffuse;
    coatDiffuse.coatDiffuse = true;
    EXPECT_TRUE(multilayerRequiredByCoat(coatDiffuse));

    PBRFeatureFlags coatNormal;
    coatNormal.coatNormal = true;
    EXPECT_TRUE(multilayerRequiredByCoat(coatNormal));

    PBRFeatureFlags coatParallax;
    coatParallax.coatParallax = true;
    EXPECT_TRUE(multilayerRequiredByCoat(coatParallax));
}

// A glint set normalises to itself: once the flag is no longer raised for it, neither feature
// may cancel the other.
TEST(AutoDefaults, GlintSurvivesNormalisationWithoutMultilayer)
{
    PBRFeatureFlags f;
    f.glint = true;

    const auto n = normaliseFeatureFlags(f);

    EXPECT_TRUE(n.glint);
    EXPECT_FALSE(n.multilayer);
}
