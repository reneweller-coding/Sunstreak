/**
 * @file Verge.cpp
 * @brief Reading data/verge.txt and data/crops.txt, the plants' and crops' shapes, and the scatter of the verge.
 * @author Rene Weller
 */
#include "Verge.h"

#include "Data.h"
#include "MathUtil.h"
#include "Rng.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>

namespace sunstreak
{

namespace
{

int g_vergeErrors = 0;   ///< lines of data/verge.txt that did not parse
int g_cropErrors = 0;    ///< lines of data/crops.txt that did not parse

/** @brief The plant looks of the verge and the water (leaf, bloom, height, sway). */
const std::vector<PlantLook> PlantTable = {
    { "grass_green", PlantShapeE::TUFT, { 86, 140, 58, 255 }, { 124, 176, 76, 255 }, 0.26f, 0.5f },
    { "grass_lush", PlantShapeE::TUFT, { 70, 152, 60, 255 }, { 132, 192, 82, 255 }, 0.32f, 0.5f },
    { "grass_dry", PlantShapeE::TUFT, { 170, 150, 82, 255 }, { 206, 186, 112, 255 }, 0.26f, 0.5f },
    { "grass_brown", PlantShapeE::TUFT, { 138, 106, 64, 255 }, { 174, 140, 86, 255 }, 0.23f, 0.5f },
    { "grass_gold", PlantShapeE::SEEDGRASS, { 196, 166, 88, 255 }, { 236, 212, 140, 255 }, 0.8f, 0.7f },
    { "tuft_dry", PlantShapeE::TUFT, { 150, 128, 88, 255 }, { 186, 162, 114, 255 }, 0.18f, 0.35f },
    { "cotton_grass", PlantShapeE::TUFT, { 108, 128, 82, 255 }, { 248, 248, 240, 255 }, 0.26f, 0.5f },
    { "flowers_red", PlantShapeE::FLOWERS, { 84, 138, 56, 255 }, { 218, 38, 30, 255 }, 0.5f, 0.6f },
    { "flowers_blue", PlantShapeE::FLOWERS, { 84, 134, 60, 255 }, { 70, 100, 216, 255 }, 0.5f, 0.6f },
    { "flowers_white", PlantShapeE::FLOWERS, { 84, 138, 56, 255 }, { 242, 242, 234, 255 }, 0.45f, 0.6f },
    { "flowers_yellow", PlantShapeE::FLOWERS, { 84, 138, 56, 255 }, { 246, 210, 40, 255 }, 0.45f, 0.6f },
    { "flowers_orange", PlantShapeE::FLOWERS, { 90, 140, 62, 255 }, { 252, 140, 24, 255 }, 0.4f, 0.6f },
    { "flowers_pink", PlantShapeE::FLOWERS, { 84, 138, 56, 255 }, { 228, 112, 162, 255 }, 0.5f, 0.6f },
    { "flowers_purple", PlantShapeE::FLOWERS, { 84, 134, 60, 255 }, { 142, 90, 192, 255 }, 0.5f, 0.6f },
    { "lupin_blue", PlantShapeE::SPIKE, { 74, 120, 66, 255 }, { 90, 92, 204, 255 }, 0.8f, 0.5f },
    { "lupin_pink", PlantShapeE::SPIKE, { 74, 120, 66, 255 }, { 204, 98, 172, 255 }, 0.8f, 0.5f },
    { "heather", PlantShapeE::MOUND, { 92, 72, 100, 255 }, { 156, 86, 152, 255 }, 0.4f, 0.12f },
    { "lavender_wild", PlantShapeE::MOUND, { 116, 126, 104, 255 }, { 130, 116, 142, 255 }, 0.38f, 0.12f },
    { "broom", PlantShapeE::MOUND, { 84, 122, 52, 255 }, { 246, 216, 32, 255 }, 0.95f, 0.15f },
    { "scrub", PlantShapeE::MOUND, { 92, 96, 62, 255 }, { 132, 130, 86, 255 }, 0.55f, 0.1f },
    { "scrub_grey", PlantShapeE::MOUND, { 98, 110, 96, 255 }, { 142, 152, 132, 255 }, 0.6f, 0.1f },
    { "scrub_green", PlantShapeE::MOUND, { 52, 78, 42, 255 }, { 92, 112, 60, 255 }, 0.75f, 0.1f },
    { "gorse", PlantShapeE::MOUND, { 58, 92, 46, 255 }, { 250, 204, 16, 255 }, 0.8f, 0.12f },
    { "spinifex", PlantShapeE::CUSHION, { 132, 142, 92, 255 }, { 216, 202, 138, 255 }, 0.4f, 0.15f },
    { "pampas", PlantShapeE::PLUME, { 128, 142, 84, 255 }, { 242, 232, 208, 255 }, 1.8f, 0.6f },
    { "bamboo_grass", PlantShapeE::LEAVES, { 82, 132, 52, 255 }, { 190, 196, 120, 255 }, 0.55f, 0.35f },
    { "ginger", PlantShapeE::LEAVES, { 40, 112, 50, 255 }, { 224, 52, 44, 255 }, 0.9f, 0.3f },
    { "protea", PlantShapeE::FLOWERS, { 96, 126, 100, 255 }, { 236, 120, 150, 255 }, 0.8f, 0.3f },
    { "pads", PlantShapeE::PADS, { 92, 134, 72, 255 }, { 240, 190, 50, 255 }, 0.8f, 0.0f },
    { "fern", PlantShapeE::FERN, { 54, 120, 56, 255 }, { 90, 162, 72, 255 }, 0.75f, 0.3f },
    { "broadleaf", PlantShapeE::LEAVES, { 34, 108, 48, 255 }, { 72, 152, 62, 255 }, 1.0f, 0.35f },
    { "reeds", PlantShapeE::REEDS, { 116, 142, 70, 255 }, { 170, 174, 94, 255 }, 1.7f, 0.6f },
    { "cattails", PlantShapeE::CATTAILS, { 96, 132, 62, 255 }, { 98, 60, 38, 255 }, 1.5f, 0.6f },
    { "lilies", PlantShapeE::PAD, { 54, 122, 70, 255 }, { 250, 242, 236, 255 }, 0.05f, 0.0f },
    { "lilies_pink", PlantShapeE::PAD, { 54, 122, 70, 255 }, { 240, 150, 190, 255 }, 0.05f, 0.0f },
    { "lotus", PlantShapeE::LOTUS, { 72, 142, 84, 255 }, { 244, 150, 192, 255 }, 1.3f, 0.3f },
    { "papyrus", PlantShapeE::UMBEL, { 94, 142, 64, 255 }, { 126, 166, 82, 255 }, 2.7f, 0.6f },
    { "grass_lawn", PlantShapeE::TUFT, { 78, 146, 58, 255 }, { 126, 182, 76, 255 }, 0.12f, 0.2f },
    { "marram", PlantShapeE::TUFT, { 138, 152, 108, 255 }, { 210, 204, 152, 255 }, 0.55f, 0.8f },
    { "bluebells", PlantShapeE::CARPET, { 66, 124, 56, 255 }, { 98, 96, 214, 255 }, 0.3f, 0.3f },
    { "ramsons", PlantShapeE::CARPET, { 58, 128, 52, 255 }, { 244, 246, 236, 255 }, 0.25f, 0.2f },
    { "desert_orange", PlantShapeE::CARPET, { 110, 138, 72, 255 }, { 252, 150, 20, 255 }, 0.2f, 0.25f },
    { "desert_yellow", PlantShapeE::CARPET, { 110, 138, 72, 255 }, { 250, 214, 30, 255 }, 0.2f, 0.25f },
    { "desert_purple", PlantShapeE::CARPET, { 110, 132, 80, 255 }, { 190, 80, 190, 255 }, 0.2f, 0.25f },
    { "cow_parsley", PlantShapeE::FLOWERS, { 88, 134, 62, 255 }, { 244, 246, 232, 255 }, 0.9f, 0.6f },
    { "foxglove", PlantShapeE::SPIKE, { 80, 126, 62, 255 }, { 196, 78, 158, 255 }, 1.0f, 0.4f },
    { "mushrooms", PlantShapeE::MOUND, { 226, 214, 190, 255 }, { 184, 72, 40, 255 }, 0.14f, 0.0f },
    { "leaves_fallen", PlantShapeE::LITTER, { 196, 110, 36, 255 }, { 216, 170, 40, 255 }, 0.05f, 0.0f },
    { "petals_pink", PlantShapeE::LITTER, { 240, 178, 200, 255 }, { 252, 226, 232, 255 }, 0.05f, 0.0f },
    { "petals_violet", PlantShapeE::LITTER, { 140, 108, 208, 255 }, { 174, 146, 228, 255 }, 0.05f, 0.0f },
    { "bilberry", PlantShapeE::MOUND, { 54, 92, 46, 255 }, { 92, 132, 60, 255 }, 0.34f, 0.1f },
    { "palmetto", PlantShapeE::FERN, { 58, 116, 52, 255 }, { 130, 168, 74, 255 }, 1.1f, 0.3f },
    { "bracken", PlantShapeE::FERN, { 92, 134, 50, 255 }, { 160, 168, 76, 255 }, 0.95f, 0.3f },
    { "hyacinth", PlantShapeE::PAD, { 70, 138, 62, 255 }, { 164, 132, 214, 255 }, 0.05f, 0.0f },
};

/**
 * @brief The crop looks: top, flank, second colour, height, row pitch, the plants of the road side, what else stands there,
 *        tulip rows.
 */
const std::vector<CropLook> CropTable = {
    { "ploughed", { 112, 82, 58, 255 }, { 84, 60, 42, 255 }, { 132, 100, 70, 255 }, 0.14f, 1.3f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BARE },
    { "wheat_green", { 108, 164, 66, 255 }, { 84, 134, 52, 255 }, { 150, 190, 90, 255 }, 0.4f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false },
    { "wheat", { 218, 178, 80, 255 }, { 190, 148, 58, 255 }, { 238, 206, 122, 255 }, 0.85f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false },
    { "barley", { 228, 194, 98, 255 }, { 198, 164, 72, 255 }, { 244, 220, 144, 255 }, 0.8f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false },
    { "stubble", { 198, 170, 102, 255 }, { 168, 140, 82, 255 }, { 150, 120, 72, 255 }, 0.12f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BARE },
    { "stubble_round", { 198, 170, 102, 255 }, { 168, 140, 82, 255 }, { 150, 120, 72, 255 }, 0.12f, 0.0f, CropEdgeE::NONE, CropExtraE::ROUND_BALES, false, CropFormE::BARE },
    { "stubble_square", { 198, 170, 102, 255 }, { 168, 140, 82, 255 }, { 150, 120, 72, 255 }, 0.12f, 0.0f, CropEdgeE::NONE, CropExtraE::SQUARE_BALES, false, CropFormE::BARE },
    { "stubble_haystacks", { 190, 164, 96, 255 }, { 164, 136, 80, 255 }, { 150, 120, 72, 255 }, 0.12f, 0.0f, CropEdgeE::NONE, CropExtraE::HAYSTACKS, false, CropFormE::BARE },
    { "stubble_straw", { 196, 176, 108, 255 }, { 170, 146, 86, 255 }, { 150, 120, 72, 255 }, 0.14f, 0.0f, CropEdgeE::NONE, CropExtraE::STRAW_STACKS, false, CropFormE::BARE },
    { "maize_young", { 104, 160, 62, 255 }, { 84, 130, 50, 255 }, { 120, 90, 60, 255 }, 0.55f, 1.6f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "maize", { 88, 138, 50, 255 }, { 66, 108, 42, 255 }, { 226, 196, 90, 255 }, 2.2f, 0.0f, CropEdgeE::STALKS, CropExtraE::NONE, false },
    { "maize_dry", { 192, 164, 88, 255 }, { 160, 132, 70, 255 }, { 150, 118, 70, 255 }, 2.0f, 0.0f, CropEdgeE::STALKS, CropExtraE::NONE, false },
    { "sunflowers", { 84, 128, 48, 255 }, { 64, 104, 40, 255 }, { 248, 200, 26, 255 }, 1.7f, 0.0f, CropEdgeE::SUNFLOWERS, CropExtraE::NONE, false },
    { "sunflowers_dry", { 128, 110, 58, 255 }, { 100, 84, 46, 255 }, { 92, 66, 40, 255 }, 1.6f, 0.0f, CropEdgeE::SUNFLOWERS, CropExtraE::NONE, false },
    { "rapeseed", { 248, 216, 36, 255 }, { 120, 156, 56, 255 }, { 255, 232, 60, 255 }, 0.95f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false },
    { "lavender", { 132, 104, 180, 255 }, { 100, 116, 84, 255 }, { 138, 120, 80, 255 }, 0.7f, 1.7f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "tulips", { 214, 40, 52, 255 }, { 84, 140, 60, 255 }, { 246, 214, 44, 255 }, 0.4f, 1.3f, CropEdgeE::NONE, CropExtraE::NONE, true, CropFormE::ROWS },
    { "vines", { 98, 142, 58, 255 }, { 72, 108, 44, 255 }, { 124, 98, 66, 255 }, 1.35f, 2.2f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS, true },
    { "vines_autumn", { 200, 110, 40, 255 }, { 160, 64, 40, 255 }, { 124, 98, 66, 255 }, 1.35f, 2.2f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS, true },
    { "vines_bare", { 118, 96, 72, 255 }, { 96, 78, 58, 255 }, { 124, 98, 66, 255 }, 1.1f, 2.2f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS, true },
    { "olives", { 132, 140, 98, 255 }, { 110, 100, 72, 255 }, { 150, 130, 86, 255 }, 0.1f, 0.0f, CropEdgeE::NONE, CropExtraE::OLIVES, false, CropFormE::BARE },
    { "agave", { 100, 150, 156, 255 }, { 72, 116, 124, 255 }, { 164, 100, 74, 255 }, 0.85f, 2.4f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "oil_palms", { 96, 140, 60, 255 }, { 80, 110, 50, 255 }, { 120, 90, 60, 255 }, 0.1f, 0.0f, CropEdgeE::NONE, CropExtraE::OIL_PALMS, false, CropFormE::BARE },
    { "bananas", { 108, 156, 64, 255 }, { 84, 124, 54, 255 }, { 120, 90, 60, 255 }, 0.1f, 0.0f, CropEdgeE::NONE, CropExtraE::BANANAS, false, CropFormE::BARE },
    { "millet", { 208, 180, 102, 255 }, { 176, 148, 80, 255 }, { 226, 196, 110, 255 }, 1.7f, 0.0f, CropEdgeE::STALKS, CropExtraE::NONE, false },
    { "sorghum", { 158, 92, 56, 255 }, { 126, 124, 62, 255 }, { 142, 66, 42, 255 }, 1.6f, 0.0f, CropEdgeE::STALKS, CropExtraE::NONE, false },
    { "soya", { 112, 156, 62, 255 }, { 88, 128, 50, 255 }, { 128, 176, 74, 255 }, 0.65f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false },
    { "soya_ripe", { 196, 164, 74, 255 }, { 164, 132, 60, 255 }, { 120, 90, 60, 255 }, 0.65f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false },
    { "potatoes", { 84, 126, 58, 255 }, { 62, 98, 46, 255 }, { 100, 76, 54, 255 }, 0.4f, 1.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "meadow", { 96, 156, 66, 255 }, { 76, 128, 54, 255 }, { 120, 90, 60, 255 }, 0.3f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::MEADOW },
    { "rye", { 184, 176, 110, 255 }, { 150, 142, 86, 255 }, { 214, 204, 140, 255 }, 1.2f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "oats", { 204, 200, 132, 255 }, { 170, 166, 100, 255 }, { 234, 228, 172, 255 }, 0.85f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "sugar_beet", { 74, 140, 54, 255 }, { 52, 104, 40, 255 }, { 110, 84, 60, 255 }, 0.4f, 1.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "cotton", { 150, 160, 120, 255 }, { 92, 108, 62, 255 }, { 250, 250, 246, 255 }, 0.9f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "sugar_cane", { 136, 172, 72, 255 }, { 112, 132, 60, 255 }, { 212, 204, 156, 255 }, 2.5f, 0.0f, CropEdgeE::STALKS, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "tobacco", { 104, 156, 62, 255 }, { 76, 120, 48, 255 }, { 116, 88, 60, 255 }, 1.4f, 1.3f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "hops", { 98, 146, 50, 255 }, { 70, 112, 40, 255 }, { 128, 100, 70, 255 }, 5.5f, 3.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS, true },
    { "flax", { 118, 142, 206, 255 }, { 96, 140, 70, 255 }, { 150, 172, 244, 255 }, 0.7f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "poppies", { 206, 70, 50, 255 }, { 108, 140, 78, 255 }, { 244, 60, 44, 255 }, 0.7f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "buckwheat", { 206, 176, 178, 255 }, { 150, 96, 80, 255 }, { 252, 238, 240, 255 }, 0.6f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "cabbages", { 112, 164, 128, 255 }, { 128, 86, 148, 255 }, { 118, 90, 62, 255 }, 0.34f, 1.2f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BEDS },
    { "lettuce", { 152, 198, 82, 255 }, { 150, 72, 72, 255 }, { 118, 90, 62, 255 }, 0.24f, 1.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BEDS },
    { "pumpkins", { 236, 134, 30, 255 }, { 72, 126, 44, 255 }, { 128, 100, 66, 255 }, 0.34f, 2.2f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BEDS },
    { "melons", { 176, 192, 96, 255 }, { 72, 126, 44, 255 }, { 172, 138, 94, 255 }, 0.24f, 2.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BEDS },
    { "onions", { 116, 164, 112, 255 }, { 82, 128, 84, 255 }, { 140, 108, 76, 255 }, 0.4f, 0.9f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "strawberries", { 70, 132, 56, 255 }, { 150, 60, 46, 255 }, { 198, 172, 112, 255 }, 0.3f, 1.2f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "asparagus_ridges", { 182, 154, 110, 255 }, { 150, 122, 84, 255 }, { 124, 100, 70, 255 }, 0.4f, 1.8f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "asparagus", { 128, 170, 86, 255 }, { 98, 140, 68, 255 }, { 172, 146, 104, 255 }, 1.3f, 1.8f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "peanuts", { 100, 148, 58, 255 }, { 74, 116, 44, 255 }, { 170, 132, 86, 255 }, 0.34f, 1.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "cassava", { 86, 142, 66, 255 }, { 62, 108, 50, 255 }, { 150, 104, 66, 255 }, 1.7f, 1.6f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "yams", { 74, 130, 54, 255 }, { 54, 100, 42, 255 }, { 146, 104, 68, 255 }, 0.9f, 1.8f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "chillies", { 70, 120, 46, 255 }, { 168, 44, 32, 255 }, { 146, 108, 74, 255 }, 0.6f, 1.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "quinoa", { 182, 70, 52, 255 }, { 150, 96, 54, 255 }, { 226, 112, 62, 255 }, 1.3f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "pineapples", { 112, 146, 110, 255 }, { 96, 118, 86, 255 }, { 162, 96, 68, 255 }, 0.7f, 1.2f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "coffee_bushes", { 46, 102, 46, 255 }, { 34, 78, 36, 255 }, { 146, 92, 60, 255 }, 1.8f, 2.4f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "tea", { 74, 136, 56, 255 }, { 52, 100, 42, 255 }, { 140, 102, 68, 255 }, 0.9f, 1.4f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::CUSHIONS },
    { "sisal", { 126, 164, 140, 255 }, { 96, 130, 110, 255 }, { 164, 116, 78, 255 }, 1.2f, 2.2f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "saffron", { 152, 112, 176, 255 }, { 98, 128, 72, 255 }, { 204, 136, 220, 255 }, 0.22f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "roses", { 222, 76, 116, 255 }, { 70, 112, 50, 255 }, { 134, 104, 74, 255 }, 1.1f, 1.8f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "alfalfa", { 80, 142, 62, 255 }, { 62, 116, 50, 255 }, { 150, 116, 190, 255 }, 0.45f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "peas", { 124, 172, 82, 255 }, { 96, 140, 66, 255 }, { 236, 240, 224, 255 }, 0.5f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "rice_flooded", { 112, 176, 74, 255 }, { 96, 150, 60, 255 }, { 150, 200, 90, 255 }, 0.28f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::FLOODED },
    { "rice", { 122, 184, 60, 255 }, { 94, 150, 48, 255 }, { 172, 204, 90, 255 }, 0.6f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "rice_gold", { 212, 180, 72, 255 }, { 180, 150, 58, 255 }, { 238, 212, 110, 255 }, 0.75f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "rice_stubble", { 176, 156, 98, 255 }, { 140, 120, 78, 255 }, { 214, 184, 104, 255 }, 0.8f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::SHEAVES },
    { "alpine", { 108, 166, 66, 255 }, { 88, 142, 58, 255 }, { 248, 220, 70, 255 }, 0.3f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::MEADOW },
    { "apple_blossom", { 122, 162, 82, 255 }, { 92, 130, 60, 255 }, { 252, 232, 240, 255 }, 3.6f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "apples", { 84, 134, 54, 255 }, { 64, 104, 42, 255 }, { 220, 48, 40, 255 }, 3.6f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "orchard_green", { 90, 140, 56, 255 }, { 68, 110, 44, 255 }, { 90, 140, 56, 255 }, 3.6f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "orchard_bare", { 128, 108, 90, 255 }, { 104, 86, 70, 255 }, { 128, 108, 90, 255 }, 3.2f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "cherry_blossom", { 250, 224, 234, 255 }, { 226, 182, 200, 255 }, { 255, 244, 250, 255 }, 4.0f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "cherries", { 72, 122, 46, 255 }, { 54, 94, 36, 255 }, { 188, 18, 40, 255 }, 4.0f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "plums", { 82, 126, 56, 255 }, { 62, 100, 44, 255 }, { 98, 60, 138, 255 }, 3.6f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "almond_blossom", { 244, 232, 232, 255 }, { 216, 192, 190, 255 }, { 250, 196, 214, 255 }, 3.6f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "almonds", { 116, 140, 80, 255 }, { 92, 112, 62, 255 }, { 176, 156, 104, 255 }, 3.6f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "peach_blossom", { 236, 146, 176, 255 }, { 206, 112, 144, 255 }, { 252, 200, 220, 255 }, 3.0f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "peaches", { 92, 142, 56, 255 }, { 70, 112, 44, 255 }, { 244, 140, 86, 255 }, 3.0f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "oranges", { 46, 102, 46, 255 }, { 32, 76, 34, 255 }, { 248, 146, 20, 255 }, 3.0f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "lemons", { 60, 116, 48, 255 }, { 44, 90, 36, 255 }, { 246, 222, 48, 255 }, 3.0f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "mangoes", { 52, 106, 46, 255 }, { 36, 80, 34, 255 }, { 238, 178, 48, 255 }, 5.5f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "cocoa", { 74, 118, 50, 255 }, { 54, 92, 38, 255 }, { 188, 94, 38, 255 }, 3.2f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "hazel", { 100, 144, 62, 255 }, { 76, 114, 48, 255 }, { 100, 144, 62, 255 }, 3.0f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "walnuts", { 104, 142, 68, 255 }, { 80, 112, 52, 255 }, { 146, 140, 76, 255 }, 6.0f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "pistachios", { 122, 142, 88, 255 }, { 96, 114, 68, 255 }, { 214, 120, 100, 255 }, 3.2f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "dates", { 112, 142, 92, 255 }, { 92, 118, 74, 255 }, { 204, 112, 42, 255 }, 6.5f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::PALMS },
    { "coconuts", { 78, 138, 56, 255 }, { 60, 110, 44, 255 }, { 156, 112, 50, 255 }, 8.0f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::PALMS },
    { "figs", { 90, 138, 58, 255 }, { 68, 104, 44, 255 }, { 90, 42, 74, 255 }, 2.80f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "cranberry bog", { 106, 42, 42, 255 }, { 80, 31, 31, 255 }, { 192, 24, 48, 255 }, 0.20f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "blueberries", { 62, 106, 58, 255 }, { 47, 80, 44, 255 }, { 74, 90, 168, 255 }, 1.00f, 1.8f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "tomatoes", { 58, 122, 42, 255 }, { 44, 92, 31, 255 }, { 216, 48, 32, 255 }, 0.60f, 1.3f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "chicory", { 90, 154, 58, 255 }, { 68, 117, 44, 255 }, { 138, 168, 232, 255 }, 0.25f, 1.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BEDS },
    { "mustard in flower", { 240, 208, 16, 255 }, { 92, 117, 36, 255 }, { 248, 224, 64, 255 }, 0.80f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "jute", { 74, 138, 52, 255 }, { 56, 104, 39, 255 }, { 120, 92, 62, 255 }, 2.50f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "taro", { 46, 122, 58, 255 }, { 34, 92, 44, 255 }, { 120, 92, 62, 255 }, 0.70f, 1.3f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BEDS },
    { "dragon fruit", { 74, 122, 58, 255 }, { 56, 92, 44, 255 }, { 224, 48, 122, 255 }, 1.50f, 2.6f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS, true },
    { "date garden in tiers", { 58, 106, 42, 255 }, { 44, 80, 31, 255 }, { 204, 112, 42, 255 }, 6.50f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::PALMS },
    { "paprika", { 58, 122, 48, 255 }, { 44, 92, 36, 255 }, { 200, 32, 16, 255 }, 0.60f, 1.1f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "artichokes", { 138, 168, 144, 255 }, { 104, 127, 109, 255 }, { 106, 74, 122, 255 }, 0.60f, 1.5f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BEDS },
    { "sesame", { 90, 138, 52, 255 }, { 68, 104, 39, 255 }, { 240, 232, 224, 255 }, 1.00f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "teff", { 168, 184, 88, 255 }, { 127, 139, 66, 255 }, { 200, 144, 72, 255 }, 0.60f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "vanilla", { 58, 122, 52, 255 }, { 44, 92, 39, 255 }, { 120, 92, 62, 255 }, 1.60f, 2.2f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS, true },
    { "cardamom", { 58, 138, 64, 255 }, { 44, 104, 48, 255 }, { 120, 92, 62, 255 }, 2.00f, 2.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "sweet potatoes", { 58, 122, 56, 255 }, { 44, 92, 42, 255 }, { 106, 42, 90, 255 }, 0.35f, 1.1f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ROWS },
    { "avocado", { 46, 90, 40, 255 }, { 34, 68, 30, 255 }, { 46, 90, 40, 255 }, 4.50f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::ORCHARD },
    { "daffodils", { 248, 224, 64, 255 }, { 56, 104, 39, 255 }, { 248, 224, 64, 255 }, 0.35f, 0.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BLOCK },
    { "wasabi", { 58, 138, 68, 255 }, { 44, 104, 51, 255 }, { 110, 140, 150, 255 }, 0.30f, 1.0f, CropEdgeE::NONE, CropExtraE::NONE, false, CropFormE::BEDS },
};

/**
 * @brief The tint a flat colour gets for the wind's variation: a shade from a hash.
 * @param[in] c  the colour
 * @param[in] k  its multiplier
 * @return the colour
 */
Color shade( Color c, float k )
{
    return scaleColor( c, k );
}

/**
 * @brief Adds one blade: a thin triangle from two points of the foot to a tip leaning away.
 * @param[in,out] m      the mesh
 * @param[in]     foot   the foot's middle
 * @param[in]     ang    the way it leans (rad)
 * @param[in]     width  the foot's width (m)
 * @param[in]     tall   the height of the tip (m)
 * @param[in]     lean   how far the tip leans (m)
 * @param[in]     a      the colour at the foot
 * @param[in]     b      the colour at the tip
 */
void blade( MeshBuilder &m, Vector3 foot, float ang, float width, float tall, float lean, Color a, Color b )
{
    const Vector3 dir = { std::cos( ang ), 0.0f, std::sin( ang ) };
    const Vector3 side = { -dir.z * width * 0.5f, 0.0f, dir.x * width * 0.5f };
    m.tri3( Vector3Subtract( foot, side ), Vector3Add( foot, side ),
            Vector3{ foot.x + dir.x * lean, foot.y + tall, foot.z + dir.z * lean }, a, a, b );
}

/**
 * @brief Adds a small pyramid: a ring of corners and an apex above its middle (no floor).
 * @param[in,out] m      the mesh
 * @param[in]     centre the middle of the ring
 * @param[in]     radius the ring's radius
 * @param[in]     tall   the apex's height above the ring
 * @param[in]     sides  the number of corners
 * @param[in]     a      the colour of the ring
 * @param[in]     b      the colour of the apex
 * @param[in]     turn   the first corner's angle
 */
void pyramid( MeshBuilder &m, Vector3 centre, float radius, float tall, int sides, Color a, Color b, float turn )
{
    const Vector3 apex = { centre.x, centre.y + tall, centre.z };
    for ( int i = 0; i < sides; ++i )
    {
        const float a0 = turn + Tau * static_cast<float>( i ) / static_cast<float>( sides );
        const float a1 = turn + Tau * static_cast<float>( i + 1 ) / static_cast<float>( sides );
        m.tri3( Vector3{ centre.x + std::cos( a0 ) * radius, centre.y, centre.z + std::sin( a0 ) * radius },
                Vector3{ centre.x + std::cos( a1 ) * radius, centre.y, centre.z + std::sin( a1 ) * radius }, apex, a, a, b );
    }
}

/**
 * @brief Adds a flat disc: a fan of triangles.
 * @param[in,out] m      the mesh
 * @param[in]     centre the middle
 * @param[in]     radius the radius
 * @param[in]     sides  the number of corners
 * @param[in]     col    the colour
 * @param[in]     turn   the first corner's angle
 */
void disc( MeshBuilder &m, Vector3 centre, float radius, int sides, Color col, float turn )
{
    pyramid( m, centre, radius, 0.0f, sides, col, col, turn );
}

/**
 * @brief A flower spike: a thin leaning stem and small separate blossoms round it, smaller towards the tip, with gaps.
 * @param[in,out] m     the mesh
 * @param[in]     foot  where the stem stands
 * @param[in]     top   its tip
 * @param[in]     from  0..1 up the stem where the blossoms begin
 * @param[in]     size  the lowest blossom's reach (m)
 * @param[in]     stem  the stem's colour
 * @param[in]     col   the blossoms' colour (two more tones are made of it)
 * @param[in]     seed  which gaps, which tones
 */
void spike( MeshBuilder &m, Vector3 foot, Vector3 top, float from, float size, Color stem, Color col, uint64_t seed )
{
    const Vector3 Up = { 0.0f, 1.0f, 0.0f };
    m.triSmooth( { foot.x - 0.016f, foot.y, foot.z }, { foot.x + 0.016f, foot.y, foot.z }, top, Up, Up, Up, stem, stem, stem );
    const Color tones[3] = { shade( col, 0.82f ), col, lerpColor( col, Color{ 255, 255, 255, 255 }, 0.4f ) };
    const float turn = hashFloat( seed, 1 ) * Tau;
    constexpr int Blossoms = 12;
    for ( int i = 0; i < Blossoms; ++i )
    {
        if ( i > 1 && i < Blossoms - 2 && hashFloat( seed, static_cast<uint64_t>( 10 + i ) ) < 0.14f ) continue;   // a gap
        const float   t = static_cast<float>( i ) / ( Blossoms - 1 );
        const float   a = turn + 2.39996f * static_cast<float>( i ), r = size * ( 1.0f - 0.65f * t );
        const Vector3 at = Vector3Lerp( foot, top, from + ( 1.0f - from ) * t );
        const Vector3 out = { std::cos( a ), 0.0f, std::sin( a ) }, side = { -out.z * r * 0.6f, 0.0f, out.x * r * 0.6f };
        // Tilted: held at the stem, its mouth out and down.
        const Vector3 tip = { at.x + out.x * r * 1.25f, at.y - r * 0.35f, at.z + out.z * r * 1.25f };
        const Color   c = tones[hash64( seed + static_cast<uint64_t>( i ) * 977 ) % 3];
        if ( i == Blossoms - 1 )   // the bud at the tip
            m.triSmooth( { at.x - r * 0.5f, at.y, at.z }, { at.x + r * 0.5f, at.y, at.z }, { at.x, at.y + r * 2.0f, at.z }, Up, Up, Up, c, c, c );
        else
            m.triSmooth( Vector3{ at.x + side.x, at.y + r * 0.45f, at.z + side.z }, Vector3{ at.x - side.x, at.y + r * 0.45f, at.z - side.z },
                         tip, Up, Up, Up, tones[0], tones[0], c );
    }
}

/**
 * @brief Builds one variant of a plant look at the origin.
 * @param[in,out] m     the mesh (empty)
 * @param[in]     look  the look
 * @param[in]     seed  the variant
 */
void buildPlant( MeshBuilder &m, const PlantLook &look, uint64_t seed )
{
    auto  j = [&]( uint64_t i ) { return hashFloat( seed * 977 + 13, i ); };
    const float h = look.m_height;
    const Color a = look.m_leaf, b = look.m_bloom;
    const Vector3 Up = { 0.0f, 1.0f, 0.0f };
    switch ( look.m_shape )
    {
    case PlantShapeE::TUFT:
    case PlantShapeE::SEEDGRASS:
    {   // Many thin blades of every length, from the ground's colour to the tip; the outer ones lean far and low.
        const bool seeds = look.m_shape == PlantShapeE::SEEDGRASS;
        const int  blades = seeds ? 10 : 14;
        for ( int i = 0; i < blades; ++i )
        {
            const float   ang = 2.39996f * static_cast<float>( i ) + j( i );
            const Vector3 dir = { std::cos( ang ), 0.0f, std::sin( ang ) };
            const float   out = ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( blades );
            const float   tall = h * ( 1.15f - 0.55f * out + 0.3f * j( 10 + i ) );
            float         lean = h * ( 0.15f + 0.8f * out * ( 0.6f + 0.8f * j( 20 + i ) ) );
            const float   wide = 0.022f + 0.022f * h;
            const Vector3 side = { -dir.z * wide * 0.5f, 0.0f, dir.x * wide * 0.5f };
            const Vector3 foot = Vector3Scale( dir, 0.14f * out );
            Vector3       tip = Vector3Add( foot, Vector3{ dir.x * lean, tall, dir.z * lean } );
            if ( seeds ) tip.x += h * 0.3f;   // (the wind: all one way)
            const Color up = lerpColor( a, b, 0.5f + 0.5f * j( 30 + i ) );
            m.triSmooth( Vector3Subtract( foot, side ), Vector3Add( foot, side ), tip, Up, Up, Up, keyA( 0.95f ), keyA( 0.95f ), up );
        }
        for ( int i = 0; seeds && i < 4; ++i )
        {   // Stalks with a small head of seeds, nodding downwind.
            const float   ang = Tau * ( static_cast<float>( i ) + j( 40 + i ) ) / 4.0f;
            const float   tall = h * ( 1.15f + 0.3f * j( 50 + i ) );
            const Vector3 foot = { std::cos( ang ) * 0.07f, 0.0f, std::sin( ang ) * 0.07f };
            const Vector3 top = { foot.x + h * 0.32f, tall, foot.z + std::sin( ang ) * h * 0.12f };
            m.triSmooth( { foot.x, 0.0f, foot.z - 0.012f }, { foot.x, 0.0f, foot.z + 0.012f }, top, Up, Up, Up, a, a, b );
            m.triSmooth( top, { top.x + 0.07f, top.y + 0.03f, top.z - 0.025f }, { top.x + 0.17f, top.y - 0.07f, top.z }, Up, Up, Up, b, b, b );
            m.triSmooth( top, { top.x + 0.17f, top.y - 0.07f, top.z }, { top.x + 0.07f, top.y + 0.03f, top.z + 0.025f }, Up, Up, Up, b, b, b );
        }
        break;
    }
    case PlantShapeE::CUSHION:
    {   // A round cushion bristling with stiff spikes.
        for ( int i = 0; i < 22; ++i )
        {
            const float   ang = 2.39996f * static_cast<float>( i );
            const float   up = 1.0f - ( static_cast<float>( i ) + 0.5f ) / 22.0f;
            const float   flat = std::sqrt( 1.0f - up * up );
            const Vector3 dir = { std::cos( ang ) * flat, up, std::sin( ang ) * flat };
            const Vector3 side = { -std::sin( ang ) * 0.045f, 0.0f, std::cos( ang ) * 0.045f };
            const Vector3 tip = { dir.x * h * 1.25f, std::max( 0.04f, dir.y * h * ( 0.9f + 0.3f * j( i ) ) ), dir.z * h * 1.25f };
            m.triSmooth( Vector3Subtract( { 0.0f, 0.03f, 0.0f }, side ), Vector3Add( { 0.0f, 0.03f, 0.0f }, side ), tip, Up, Up, Up, a, a,
                         lerpColor( a, b, 0.4f + 0.6f * j( 30 + i ) ) );
        }
        break;
    }
    case PlantShapeE::CARPET:
        for ( int i = 0; i < 4; ++i )
        {
            const float ang = Tau * ( static_cast<float>( i ) + j( i ) ) / 4.0f;
            blade( m, Vector3{ 0.0f, 0.0f, 0.0f }, ang, 0.06f, h * 0.55f, h * 0.7f, shade( a, 0.8f ), a );
        }
        for ( int i = 0; i < 12; ++i )
        {   // Heads over a patch of a metre or so, one triangle each.
            const float   ang = 2.39996f * static_cast<float>( i ), out = 0.19f * std::sqrt( static_cast<float>( i ) + 0.3f );
            const float   turn = j( 40 + i ) * Tau, r = 0.11f;
            const Vector3 c = { std::cos( ang ) * out, h * ( 0.55f + 0.45f * j( 20 + i ) ), std::sin( ang ) * out };
            const Color   col = shade( b, 0.9f + 0.22f * j( 30 + i ) );
            m.triSmooth( { c.x + std::cos( turn ) * r, c.y, c.z + std::sin( turn ) * r },
                         { c.x + std::cos( turn + 4.2f ) * r, c.y + 0.02f, c.z + std::sin( turn + 4.2f ) * r },
                         { c.x + std::cos( turn + 2.1f ) * r, c.y - 0.02f, c.z + std::sin( turn + 2.1f ) * r }, Up, Up, Up, col, col, col );
        }
        break;
    case PlantShapeE::LITTER:
        for ( int i = 0; i < 14; ++i )
        {
            const float   ang = 2.39996f * static_cast<float>( i ), out = 0.12f * std::sqrt( static_cast<float>( i ) + j( i ) ) * 1.6f;
            const float   turn = j( 20 + i ) * Tau, r = 0.05f + 0.03f * j( 40 + i ), y = 0.045f + 0.001f * static_cast<float>( i );
            const Vector3 c = { std::cos( ang ) * out, y, std::sin( ang ) * out };
            const Color   col = i % 2 ? a : b;
            m.triSmooth( { c.x + std::cos( turn ) * r, y, c.z + std::sin( turn ) * r },
                         { c.x + std::cos( turn + 4.2f ) * r, y, c.z + std::sin( turn + 4.2f ) * r },
                         { c.x + std::cos( turn + 2.1f ) * r, y, c.z + std::sin( turn + 2.1f ) * r }, Up, Up, Up, col, col, col );
        }
        break;
    case PlantShapeE::PLUME:
        for ( int i = 0; i < 6; ++i )
        {   // Fine blades arching up and over.
            const float   ang = Tau * ( static_cast<float>( i ) + 0.7f * j( i ) ) / 6.0f;
            const float   tall = h * ( 0.45f + 0.3f * j( 10 + i ) ), lean = h * ( 0.35f + 0.3f * j( 20 + i ) );
            const Vector3 dir = { std::cos( ang ), 0.0f, std::sin( ang ) }, side = { -dir.z * 0.022f, 0.0f, dir.x * 0.022f };
            const Vector3 mid = { dir.x * lean * 0.55f, tall, dir.z * lean * 0.55f };
            const Vector3 tip = { dir.x * lean * 1.2f, tall * 0.62f, dir.z * lean * 1.2f };
            m.triSmooth( Vector3Negate( side ), side, mid, Up, Up, Up, shade( a, 0.8f ), shade( a, 0.8f ), a );
            m.triSmooth( Vector3Subtract( mid, side ), Vector3Add( mid, side ), tip, Up, Up, Up, a, a, shade( a, 1.2f ) );
        }
        for ( int i = 0; i < 3; ++i )
        {   // Tall stalks with loose feathery plumes, nodding a little.
            const float   ang = Tau * ( static_cast<float>( i ) + 0.6f * j( 30 + i ) ) / 3.0f;
            const float   up = h * ( 0.95f + 0.4f * j( 40 + i ) );
            const Vector3 dir = { std::cos( ang ), 0.0f, std::sin( ang ) };
            const Vector3 neck = { dir.x * h * 0.14f, up * 0.74f, dir.z * h * 0.14f };
            const Vector3 head = { dir.x * h * 0.24f, up, dir.z * h * 0.24f };
            m.triSmooth( { -0.012f, 0.0f, 0.0f }, { 0.012f, 0.0f, 0.0f }, neck, Up, Up, Up, a, a, shade( a, 1.2f ) );
            const size_t first = m.vertexCount();
            for ( int k = 0; k < 4; ++k )
            {   // Feathers hanging off the stalk's end to all sides.
                const float   t = static_cast<float>( k ) / 4.0f, round = ang + 2.39996f * static_cast<float>( k );
                const Vector3 at = Vector3Lerp( neck, head, t );
                const float   wide = h * 0.11f * ( 1.0f - 0.5f * t ), rise = ( up - neck.y ) * 0.42f;
                const Vector3 out = { std::cos( round ) * wide, 0.0f, std::sin( round ) * wide };
                m.triSmooth( at, Vector3{ at.x + out.x, at.y + rise * 0.35f, at.z + out.z }, Vector3{ at.x + out.x * 0.15f, at.y + rise, at.z + out.z * 0.15f },
                             Up, Up, Up, shade( b, 0.86f ), shade( b, 0.95f ), b );
            }
            m.leaves( first );
        }
        break;
    case PlantShapeE::PADS:
        for ( int i = 0; i < 3; ++i )
        {   // Flat round pads on one another, a flower or two.
            const float   ang = j( i ) * Tau;
            const float   r = h * ( 0.3f - 0.03f * static_cast<float>( i ) );
            const Vector3 c = { std::cos( ang ) * r * 0.8f * static_cast<float>( i % 3 ), r + h * 0.26f * static_cast<float>( i ), std::sin( ang ) * r * 0.6f };
            const Vector3 across = { std::cos( ang + 1.2f ), 0.0f, std::sin( ang + 1.2f ) };
            for ( int k = 0; k < 6; ++k )
            {
                const float a0 = Tau * static_cast<float>( k ) / 6.0f, a1 = Tau * static_cast<float>( k + 1 ) / 6.0f;
                m.tri( c, Vector3Add( c, Vector3Add( Vector3Scale( across, std::cos( a0 ) * r ), Vector3{ 0.0f, std::sin( a0 ) * r, 0.0f } ) ),
                       Vector3Add( c, Vector3Add( Vector3Scale( across, std::cos( a1 ) * r ), Vector3{ 0.0f, std::sin( a1 ) * r, 0.0f } ) ),
                       shade( a, 0.85f + 0.07f * static_cast<float>( i ) ) );
            }
            if ( i == 2 ) pyramid( m, Vector3{ c.x, c.y + r * 0.9f, c.z }, 0.05f, 0.08f, 4, b, b, 0.0f );
        }
        break;
    case PlantShapeE::FLOWERS:
        for ( int i = 0; i < 3; ++i )
        {
            const float ang = Tau * ( static_cast<float>( i ) + 0.6f * j( i ) ) / 3.0f;
            blade( m, Vector3{ 0.0f, 0.0f, 0.0f }, ang, 0.06f, h * ( 0.55f + 0.2f * j( 10 + i ) ), h * 0.25f, shade( a, 0.8f ), a );
        }
        for ( int i = 0; i < 2; ++i )
        {
            const float ang = Tau * ( 0.5f * static_cast<float>( i ) + 0.3f * j( 30 + i ) ) + 0.4f;
            const float up = h * ( 0.8f + 0.25f * j( 40 + i ) ), out = h * 0.3f;
            blade( m, Vector3{ 0.0f, 0.0f, 0.0f }, ang, 0.035f, up, out, a, a );
            pyramid( m, Vector3{ std::cos( ang ) * out, up - 0.03f, std::sin( ang ) * out }, 0.065f, 0.07f, 4, b, shade( b, 1.12f ),
                     j( 50 + i ) * Tau );
        }
        break;
    case PlantShapeE::SPIKE:
    {   // Leaves at the foot, a slight lean and the blossoms; the three variants are three heights.
        for ( int i = 0; i < 3; ++i )
        {
            const float ang = Tau * ( static_cast<float>( i ) + 0.5f * j( i ) ) / 3.0f;
            blade( m, Vector3{ 0.0f, 0.0f, 0.0f }, ang, 0.13f, h * 0.24f, h * 0.3f, shade( a, 0.8f ), a );
        }
        const float tall = h * ( 0.8f + 0.25f * static_cast<float>( seed % 3 ) ), ang = j( 9 ) * Tau, lean = tall * 0.12f;
        spike( m, { 0.0f, 0.0f, 0.0f }, { std::cos( ang ) * lean, tall, std::sin( ang ) * lean }, 0.34f, 0.11f, shade( a, 0.9f ), b, seed * 131 );
        break;
    }
    case PlantShapeE::MOUND:
    {   // A round cushion, the light running over it, and a smaller one beside it.
        const size_t first = m.vertexCount();
        const float  turn = j( 1 ) * Tau, r = h * 0.8f;
        const Color  low = shade( a, 0.85f ), side = lerpColor( a, b, 0.5f );
        auto         ring = [&]( int k, float radius, float y )
        {
            const float at = turn + Tau * static_cast<float>( k ) / 6.0f;
            const float out = radius * ( 0.85f + 0.3f * j( 60 + k % 6 ) );
            return Vector3{ std::cos( at ) * out, y, std::sin( at ) * out };
        };
        for ( int k = 0; k < 6; ++k )
        {
            const Vector3 p = ring( k, r * 0.8f, 0.0f ), q = ring( k + 1, r * 0.8f, 0.0f );
            const Vector3 s = ring( k, r, h * 0.55f ), t = ring( k + 1, r, h * 0.55f );
            m.tri3( p, t, q, low, side, low );
            m.tri3( p, s, t, low, side, side );
            m.tri3( s, Vector3{ 0.0f, h, 0.0f }, t, side, b, side );
        }
        pyramid( m, Vector3{ h * 0.9f * ( j( 2 ) - 0.5f ), 0.0f, h * 0.9f * ( j( 3 ) - 0.5f ) }, h * 0.4f, h * 0.7f, 4, a,
                 shade( b, 1.1f ), j( 4 ) * Tau );
        m.smoothNormals( first, 180.0f );
        m.leaves( first );
        break;
    }
    case PlantShapeE::FERN:
        for ( int i = 0; i < 7; ++i )
        {   // Fronds rising in an arc and hanging over at the tip.
            const float   ang = Tau * ( static_cast<float>( i ) + 0.5f * j( i ) ) / 7.0f;
            const float   reach = h * ( 0.65f + 0.3f * j( 10 + i ) ), rise = h * ( 0.75f + 0.45f * j( 20 + i ) );
            const Vector3 dir = { std::cos( ang ), 0.0f, std::sin( ang ) };
            const Vector3 side = { -dir.z * h * 0.14f, 0.0f, dir.x * h * 0.14f };
            const Vector3 foot = { 0.0f, 0.02f, 0.0f }, mid = { dir.x * reach * 0.55f, rise, dir.z * reach * 0.55f };
            const Vector3 tip = { dir.x * reach * 1.15f, rise * 0.62f, dir.z * reach * 1.15f };
            const Color   green = lerpColor( a, b, j( 30 + i ) );
            m.triSmooth( foot, Vector3Add( mid, side ), Vector3Subtract( mid, side ), Up, Up, Up, shade( a, 0.8f ), green, green );
            m.triSmooth( Vector3Subtract( mid, side ), Vector3Add( mid, side ), tip, Up, Up, Up, green, green, b );
        }
        break;
    case PlantShapeE::LEAVES:
        for ( int i = 0; i < 6; ++i )
        {   // Broad leaves standing up, their tips bending out.
            const float   ang = 2.39996f * static_cast<float>( i ) + j( i );
            const Vector3 dir = { std::cos( ang ), 0.0f, std::sin( ang ) };
            const float   tall = h * ( 0.75f + 0.5f * j( 10 + i ) ), out = h * ( 0.2f + 0.3f * j( 20 + i ) );
            const Vector3 side = { -dir.z * h * 0.16f, 0.0f, dir.x * h * 0.16f };
            const Vector3 foot = { dir.x * 0.04f, 0.02f, dir.z * 0.04f };
            const Vector3 mid = { dir.x * out * 0.6f, tall * 0.65f, dir.z * out * 0.6f };
            const Vector3 tip = { dir.x * out * 1.5f, tall, dir.z * out * 1.5f };
            const Color   green = lerpColor( a, shade( a, 1.35f ), j( 30 + i ) );
            m.triSmooth( foot, Vector3Add( mid, side ), Vector3Subtract( mid, side ), Up, Up, Up, shade( a, 0.8f ), green, green );
            m.triSmooth( Vector3Subtract( mid, side ), Vector3Add( mid, side ), tip, Up, Up, Up, green, green, shade( green, 1.15f ) );
        }
        if ( b.r > b.g )   // (a red flower spike: wild ginger)
            spike( m, { 0.0f, 0.0f, 0.0f }, { 0.05f, h * 0.95f, 0.03f }, 0.55f, 0.09f, a, b, seed * 131 );
        break;
    case PlantShapeE::REEDS:
    case PlantShapeE::CATTAILS:
        for ( int i = 0; i < 6; ++i )
        {
            const float ang = Tau * ( static_cast<float>( i ) + 0.7f * j( i ) ) / 6.0f;
            const float up = h * ( 0.7f + 0.4f * j( 10 + i ) ), lean = h * 0.12f * j( 20 + i );
            const Vector3 foot = { std::cos( ang ) * 0.08f, 0.0f, std::sin( ang ) * 0.08f };
            if ( look.m_shape == PlantShapeE::REEDS )
                blade( m, foot, ang, 0.07f, up, lean, shade( a, 0.8f ), b );
            else
            {
                blade( m, foot, ang, 0.06f, up * ( i < 3 ? 1.0f : 0.8f ), lean, shade( a, 0.8f ), a );
                if ( i < 3 )
                    pyramid( m, Vector3{ foot.x + std::cos( ang ) * lean, up * 0.78f, foot.z + std::sin( ang ) * lean }, 0.04f,
                             0.3f, 4, shade( b, 0.8f ), b, 0.0f );
            }
        }
        break;
    case PlantShapeE::PAD:
        disc( m, Vector3{ 0.0f, 0.03f, 0.0f }, 0.32f, 6, a, j( 1 ) * Tau );
        disc( m, Vector3{ 0.55f * ( j( 2 ) - 0.5f ) + 0.45f, 0.03f, 0.5f * ( j( 3 ) - 0.5f ) }, 0.22f, 5, shade( a, 1.1f ), j( 4 ) * Tau );
        pyramid( m, Vector3{ 0.05f, 0.04f, 0.04f }, 0.07f, 0.08f, 5, b, shade( b, 1.05f ), 0.0f );
        break;
    case PlantShapeE::LOTUS:
        disc( m, Vector3{ 0.0f, h * 0.55f, 0.0f }, 0.5f, 6, a, j( 1 ) * Tau );
        blade( m, Vector3{ 0.0f, 0.0f, 0.0f }, 0.0f, 0.04f, h * 0.55f, 0.0f, shade( a, 0.7f ), a );
        blade( m, Vector3{ 0.5f, 0.0f, 0.3f }, 1.0f, 0.04f, h, 0.0f, shade( a, 0.7f ), a );
        pyramid( m, Vector3{ 0.5f, h, 0.3f }, 0.14f, 0.2f, 6, shade( b, 0.95f ), shade( b, 1.1f ), 0.0f );
        break;
    case PlantShapeE::UMBEL:
        for ( int i = 0; i < 2; ++i )
        {
            const float ang = Tau * ( static_cast<float>( i ) * 0.5f + 0.3f * j( i ) );
            const Vector3 foot = { std::cos( ang ) * 0.12f, 0.0f, std::sin( ang ) * 0.12f };
            const float up = h * ( 0.75f + 0.3f * j( 10 + i ) );
            blade( m, foot, ang, 0.05f, up, 0.1f, shade( a, 0.75f ), a );
            const Vector3 top = { foot.x + std::cos( ang ) * 0.1f, up, foot.z + std::sin( ang ) * 0.1f };
            for ( int r = 0; r < 5; ++r )
            {
                const float ra = Tau * static_cast<float>( r ) / 5.0f + j( 20 + i );
                const Vector3 tip = { top.x + std::cos( ra ) * 0.5f, top.y - 0.25f, top.z + std::sin( ra ) * 0.5f };
                const Vector3 side = { -std::sin( ra ) * 0.03f, 0.0f, std::cos( ra ) * 0.03f };
                m.tri3( Vector3Subtract( top, side ), Vector3Add( top, side ), tip, a, a, b );
            }
        }
        break;
    case PlantShapeE::COUNT: break;
    }
    if ( look.m_sway > 0.0f ) m.applySway( look.m_sway );
}

/**
 * @brief The prototypes of every plant look, three variants each, built once.
 * @return them (look * 3 + variant)
 */
const std::vector<MeshBuilder> &plantProtos()
{
    static const std::vector<MeshBuilder> protos = []
    {
        std::vector<MeshBuilder> out( PlantTable.size() * 3 );
        for ( size_t l = 0; l < PlantTable.size(); ++l )
            for ( uint64_t v = 0; v < 3; ++v ) buildPlant( out[l * 3 + v], PlantTable[l], v + 1 );
        return out;
    }();
    return protos;
}

/**
 * @brief Reads the months of a line: "all", "5-8", "11-2" (round the year's end), "3,4,10".
 * @param[in]  text    the field
 * @param[out] months  the bits, January first
 * @return false if a word is wrong
 */
bool parseMonths( const std::string &text, uint16_t &months )
{
    months = 0;
    for ( const std::string &w : splitLine( text, ',' ) )
    {
        if ( w == "all" )
        {
            months = 0xFFF;
            continue;
        }
        char       *end = nullptr;
        const long  a = std::strtol( w.c_str(), &end, 10 );
        long        b = a;
        if ( end == w.c_str() || a < 1 || a > 12 ) return false;
        if ( *end == '-' )
        {
            const char *rest = end + 1;
            b = std::strtol( rest, &end, 10 );
            if ( end == rest || b < 1 || b > 12 ) return false;
        }
        if ( *end != 0 ) return false;
        for ( long m = a - 1;; m = ( m + 1 ) % 12 )
        {
            months = static_cast<uint16_t>( months | ( 1u << m ) );
            if ( m == b - 1 ) break;
        }
    }
    return months != 0;
}

/**
 * @brief Reads a plant data file: NAME | WHERE | MONTHS | LOOK | SHARE [| OPTION ...].
 * @param[in]  file    the file's name below data/
 * @param[in]  crops   true for data/crops.txt (looks from the crop table), false for the plant table
 * @param[out] errors  the lines that were wrong
 * @return the lines
 */
std::vector<PlantLine> readPlants( const char *file, bool crops, int &errors )
{
    errors = 0;
    std::vector<PlantLine> out;
    for ( const std::string &line : dataLines( dataText( file ) ) )
    {
        const std::vector<std::string> f = splitLine( line, '|' );
        PlantLine                      p;
        if ( f.size() < 5 || !lifeParseWhere( f[1], p.m_where, file, line ) || !parseMonths( f[2], p.m_months ) )
        {
            ++errors;
            continue;
        }
        p.m_name = f[0];
        p.m_crop = crops;
        if ( crops )
        {
            for ( size_t i = 0; i < CropTable.size(); ++i )
                if ( f[3] == CropTable[i].m_name ) p.m_look = static_cast<int>( i );
        }
        else
        {
            for ( size_t i = 0; i < PlantTable.size(); ++i )
                if ( f[3] == PlantTable[i].m_name ) p.m_look = static_cast<int>( i );
        }
        p.m_share = std::strtof( f[4].c_str(), nullptr );
        if ( p.m_look < 0 || !( p.m_share > 0.0f && p.m_share <= 1.0f ) )
        {
            ++errors;
            continue;
        }
        for ( size_t k = 5; k < f.size(); ++k )
        {
            if ( f[k] == "dry" )
                p.m_climates = static_cast<uint8_t>( p.m_climates | ( 1u << static_cast<unsigned>( ClimateE::ARID ) ) );
            else if ( f[k] == "humid" )
                p.m_climates = static_cast<uint8_t>( p.m_climates | ( 1u << static_cast<unsigned>( ClimateE::TROPICAL ) ) );
            else if ( f[k] == "cool" )
                p.m_climates = static_cast<uint8_t>( p.m_climates | ( 1u << static_cast<unsigned>( ClimateE::COLD ) ) );
            else if ( f[k] == "mild" )
                p.m_climates = static_cast<uint8_t>( p.m_climates | ( 1u << static_cast<unsigned>( ClimateE::TEMPERATE ) ) );
            else if ( !lifeParseOption( f[k], p.m_where ) )
                ++errors;
        }
        out.push_back( std::move( p ) );
    }
    return out;
}

}   // namespace

const std::vector<PlantLook> &plantLooks()
{
    return PlantTable;
}

const std::vector<CropLook> &cropLooks()
{
    return CropTable;
}

const std::vector<PlantLine> &vergeLines()
{
    static DataCache<std::vector<PlantLine>> cache;
    return cache.get( [] { return readPlants( "verge.txt", false, g_vergeErrors ); } );
}

const std::vector<PlantLine> &cropLines()
{
    static DataCache<std::vector<PlantLine>> cache;
    return cache.get( [] { return readPlants( "crops.txt", true, g_cropErrors ); } );
}

int vergeErrors()
{
    return ( vergeLines(), g_vergeErrors );
}

int cropErrors()
{
    return ( cropLines(), g_cropErrors );
}

int monthOf( float date )
{
    if ( date < 0.0f )
    {
        const std::time_t now = std::time( nullptr );
        std::tm           t{};
#ifdef _WIN32
        localtime_s( &t, &now );
#else
        localtime_r( &now, &t );
#endif
        date = static_cast<float>( t.tm_yday ) / 365.0f;
    }
    return std::clamp( static_cast<int>( std::floor( date * 12.0f ) ), 0, 11 );
}

bool plantBelongs( const PlantLine &line, const LifeContext &ctx, int month )
{
    if ( !( line.m_months & ( 1u << month ) ) ) return false;
    if ( line.m_climates && !( line.m_climates & ( 1u << static_cast<unsigned>( ctx.m_climate ) ) ) ) return false;
    LifeContext c = ctx;
    c.m_season = LifeAnyTime;   // the lines name months, not seasons
    return lifeBelongs( line.m_where, c );
}

bool plantInWater( int look )
{
    if ( look < 0 || look >= static_cast<int>( PlantTable.size() ) ) return false;
    const PlantShapeE s = PlantTable[static_cast<size_t>( look )].m_shape;
    return s == PlantShapeE::REEDS || s == PlantShapeE::CATTAILS || s == PlantShapeE::PAD || s == PlantShapeE::LOTUS ||
           s == PlantShapeE::UMBEL;
}

PlantChoice plantsFor( const std::vector<PlantLine> &lines, const LifeContext &ctx, int month, bool water )
{
    PlantChoice out;
    for ( const PlantLine &l : lines )
    {
        if ( water != ( !l.m_crop && plantInWater( l.m_look ) ) ) continue;
        if ( !plantBelongs( l, ctx, month ) ) continue;
        // The more particular its words, the likelier it is picked among the others.
        float weight = 1.0f;
        // A country's line weighs twice, a region's three times, a place's four (whereRank() 3, 4, 5).
        if ( const int rank = whereRank( l.m_where.m_where, ctx.m_is ); rank >= 3 )
            weight = static_cast<float>( rank - 1 );
        out.m_lines.push_back( &l );
        out.m_weights.push_back( l.m_share * weight );
        out.m_total += l.m_share;
    }
    return out;
}

const PlantLine *pickPlant( const PlantChoice &choice, float roll )
{
    // The lines share the span of their shares' sum by their weights; a span under one leaves the rest of the roll to none.
    float sum = 0.0f;
    for ( float w : choice.m_weights ) sum += w;
    if ( sum <= 0.0f ) return nullptr;
    float       acc = 0.0f;
    const float at = roll * std::max( 1.0f, choice.m_total );
    for ( size_t i = 0; i < choice.m_lines.size(); ++i )
    {
        acc += choice.m_total * choice.m_weights[i] / sum;
        if ( at < acc ) return choice.m_lines[i];
    }
    return nullptr;
}

void plantAppend( MeshBuilder &out, int look, Vector3 pos, float yaw, float scale, uint64_t seed, const Color *soil )
{
    if ( look < 0 || look >= static_cast<int>( PlantTable.size() ) ) return;
    const Color own = scaleColor( PlantTable[static_cast<size_t>( look )].m_leaf, 0.9f );
    const Color keys[3] = { soil ? lerpColor( *soil, own, 0.3f ) : own, own, own };
    out.append( plantProtos()[static_cast<size_t>( look ) * 3 + seed % 3], pos, yaw, scale, 1.0f, keys );
}

void baleAppend( MeshBuilder &out, CropExtraE extra, Vector3 pos, float yaw, uint64_t seed )
{
    MeshBuilder m;
    auto        j = [&]( uint64_t i ) { return hashFloat( seed * 53 + 7, i ); };
    const Color straw = { 214, 182, 96, 255 }, dark = { 170, 138, 70, 255 };
    switch ( extra )
    {
    case CropExtraE::ROUND_BALES:
    {
        const bool wrapped = j( 1 ) < 0.25f;
        const Color body = wrapped ? Color{ 214, 218, 224, 255 } : straw;
        m.tube( Vector3{ -0.6f, 0.7f, 0.0f }, Vector3{ 0.6f, 0.7f, 0.0f }, 0.7f, 7, body, Mat{}, true );
        if ( j( 2 ) < 0.5f ) m.tube( Vector3{ 1.9f, 0.7f, 0.2f }, Vector3{ 3.1f, 0.7f, 0.2f }, 0.7f, 7, body, Mat{}, true );
        break;
    }
    case CropExtraE::SQUARE_BALES:
        for ( int i = 0; i < 3; ++i )
            m.box( Vector3{ -0.5f + 0.5f * static_cast<float>( i ), 0.22f, 0.0f }, Vector3{ 0.45f, 0.22f, 0.4f }, i % 2 ? straw : dark );
        for ( int i = 0; i < 2; ++i )
            m.box( Vector3{ -0.25f + 0.5f * static_cast<float>( i ), 0.66f, 0.0f }, Vector3{ 0.45f, 0.22f, 0.4f }, i % 2 ? dark : straw );
        m.box( Vector3{ 0.0f, 1.1f, 0.0f }, Vector3{ 0.45f, 0.22f, 0.4f }, straw );
        break;
    case CropExtraE::HAYSTACKS:
        m.cylinder( Vector3{ 0.0f, 0.0f, 0.0f }, 0.07f, 0.06f, 3.4f, 4, Color{ 94, 70, 48, 255 } );
        pyramid( m, Vector3{ 0.0f, 0.55f, 0.0f }, 1.25f, 2.3f, 7, dark, straw, j( 3 ) * Tau );
        pyramid( m, Vector3{ 0.0f, 0.55f, 0.0f }, 1.25f, -0.2f, 7, dark, dark, 0.0f );
        break;
    case CropExtraE::STRAW_STACKS:
        pyramid( m, Vector3{ 0.0f, 0.0f, 0.0f }, 1.2f, 1.6f, 8, Color{ 196, 170, 100, 255 }, Color{ 224, 204, 140, 255 }, j( 4 ) * Tau );
        pyramid( m, Vector3{ 0.0f, 1.4f, 0.0f }, 0.28f, 0.7f, 5, straw, Color{ 232, 212, 150, 255 }, 0.0f );
        break;
    default: return;
    }
    out.append( m, pos, yaw, 0.9f + 0.2f * j( 5 ) );
}

int vergeScatter( const VergeCell &cell, MeshBuilder &out, int budget )
{
    if ( cell.m_choice.m_total <= 0.0f || cell.m_choice.m_lines.empty() || budget <= 0 || !cell.m_ground ) return 0;
    // In drifts: thick here, thin a few metres on.
    const float along = static_cast<float>( cell.m_segment ) / 3.0f;
    const long  whole = static_cast<long>( std::floor( along ) );
    const float t = along - static_cast<float>( whole );
    const float drift = 0.4f + 1.2f * lerpf( hashFloat( cell.m_seed + 9, static_cast<uint64_t>( whole ) ),
                                             hashFloat( cell.m_seed + 9, static_cast<uint64_t>( whole + 1 ) ), t * t * ( 3.0f - 2.0f * t ) );
    const float density = std::min( 1.0f, cell.m_choice.m_total * drift );
    const int   tries = VergePerSegment;
    int         placed = 0;
    for ( int i = 0; i < tries && placed < budget; ++i )
    {
        const uint64_t k = static_cast<uint64_t>( cell.m_segment ) * 64 + static_cast<uint64_t>( i );
        if ( hashFloat( cell.m_seed + 1, k ) >= density ) continue;
        const float u = hashFloat( cell.m_seed + 2, k ) * cell.m_length;
        // More of them near the road: the distance follows a power curve; the far ones thin out.
        const float d = VergeNear + ( VergeReach - VergeNear ) * std::pow( hashFloat( cell.m_seed + 3, k ), 1.6f );
        if ( d > cell.m_reach || hashFloat( cell.m_seed + 4, k ) < 0.55f * ( d - VergeNear ) / ( VergeReach - VergeNear ) ) continue;
        if ( cell.m_free && !cell.m_free( u, d ) ) continue;
        const PlantLine *line = pickPlant( cell.m_choice, hashFloat( cell.m_seed + 5, k ) * std::min( 1.0f, cell.m_choice.m_total ) );
        if ( !line ) continue;
        const float    scale = 0.75f + 0.6f * hashFloat( cell.m_seed + 6, k );
        const uint64_t variant = hash64( cell.m_seed + k );
        // Grass with seed heads leans downwind, everything else stands any way.
        const bool  leaning = PlantTable[static_cast<size_t>( line->m_look )].m_shape == PlantShapeE::SEEDGRASS;
        const float yaw = leaning ? 0.9f + 0.6f * hashFloat( cell.m_seed + 7, k ) : hashFloat( cell.m_seed + 7, k ) * Tau;
        plantAppend( out, line->m_look, cell.m_ground( u, d ), yaw, scale, variant, cell.m_soil.a ? &cell.m_soil : nullptr );
        ++placed;
        // Flowers of a carpet come in patches: two more beside the first.
        for ( int n = 1; n <= 2 && PlantTable[static_cast<size_t>( line->m_look )].m_shape == PlantShapeE::CARPET && placed < budget; ++n )
        {
            const float u2 = u + ( n == 1 ? 1.1f : -0.9f ), d2 = d + 0.7f * static_cast<float>( n );
            if ( u2 < 0.0f || u2 > cell.m_length || d2 > cell.m_reach || ( cell.m_free && !cell.m_free( u2, d2 ) ) ) continue;
            plantAppend( out, line->m_look, cell.m_ground( u2, d2 ), yaw + 2.1f * static_cast<float>( n ), scale, variant + static_cast<uint64_t>( n ),
                         cell.m_soil.a ? &cell.m_soil : nullptr );
            ++placed;
        }
    }
    return placed;
}

}   // namespace sunstreak
