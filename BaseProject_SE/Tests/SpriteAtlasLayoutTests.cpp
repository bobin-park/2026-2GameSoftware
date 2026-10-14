#include "../SimpleGame/SpriteAtlasLayout.h"

using tutorial::SpriteAtlasRegion;
using tutorial::SupportsSpriteAtlasDimensions;

static_assert(SpriteAtlasRegion(0).bottom == 350, "Giraffe feet must not be cut at y=313");
static_assert(SpriteAtlasRegion(4).top == 350, "Rabbit must exclude giraffe feet");
static_assert(SpriteAtlasRegion(4).bottom == 695, "Rabbit feet must be preserved");
static_assert(SpriteAtlasRegion(8).top == 695, "Human must exclude rabbit feet");
static_assert(SpriteAtlasRegion(12).top == 982, "House must exclude human legs");
static_assert(SpriteAtlasRegion(12).right == 365, "Cottage extends past uniform column");
static_assert(SpriteAtlasRegion(13).left == SpriteAtlasRegion(12).right, "No cottage/lantern overlap");
static_assert(SpriteAtlasRegion(15).bottom == 1254, "Reeds must stay inside image bounds");

// Compile-time regression checks: no OpenGL context or runtime PNG decoder required.
static_assert(SupportsSpriteAtlasDimensions(1254, 1254), "Approved v5 atlas must load");
static_assert(SupportsSpriteAtlasDimensions(1024, 1024), "Regular atlas must load");
static_assert(SupportsSpriteAtlasDimensions(1253, 1255), "Normalized UVs support fractional cell sizes");
static_assert(SupportsSpriteAtlasDimensions(4096, 4096), "Maximum supported atlas must load");
static_assert(!SupportsSpriteAtlasDimensions(0, 1254), "Empty images must be rejected");
static_assert(!SupportsSpriteAtlasDimensions(1254, 0), "Empty images must be rejected");
static_assert(!SupportsSpriteAtlasDimensions(3, 4), "Each axis must contain at least four texels");
static_assert(!SupportsSpriteAtlasDimensions(4097, 1254), "Oversized images must be rejected");
static_assert(!SupportsSpriteAtlasDimensions(1254, 4097), "Oversized images must be rejected");
