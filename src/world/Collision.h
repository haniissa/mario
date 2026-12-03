#pragma once

//--------------------------------------------------------
// @file Collision.h  -- moving AABB through a tile grid.
// the classic approcahc for tile platformers: resolve one axis at a time
// 1. Move along X. if the body now overlaps a solid tile, push it back out
// 	along X and kill horizontal velocity.
// 2. Move along Y same idea, but here we also report "which" tile we hit
// 	bacuse4 a head-bump needs t know which block to animate
//
// Resolving axes separately is what lets you slide along a wall while falling
// and it avoids the corner-snagging you get from testing both axes at once
// -------------------------------------------------------------------
//

#include "../core/Math.h"
#include "../world/TileMap.h"

namespace mario {
	struct CollisionResult {
		bool hitLeft = false;
		bool hitRight = false;
		bool hitCeiling = false;
		bool landed = false;

		///Tile invloved in the vertial collision, for head-bump handling
		/// 1. when nothing was hit
		int tileX = -1;
		int tileY = -1;
	};

	///Integrate "position" by "velocity * dt" , resolving against solid tiles.
	/// "velocity" is zeroed on whichever axis collided
	CollisionResult moveAndCollide(const TileMap& map, Vec2& position, Vec2& velocity,	const Vec2& size, float dt);

	///True if the body currently overlaps any solid tile.
	bool overlapsSolid(const TileMap& amp, const Vec2& position, const Vec2& size);

	///True if a body of "size" standing at "psotion" has solid ground within
	/// "probe" pixels below its feet
	bool isOnGround(const TileMap& map, const Vec2& position, const Vec2& size,
		float probe = 1.0F);
} // namespace mario
