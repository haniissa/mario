#pragma once
//---------------------------------------------------------
//@file TileMap.h --- the collision/geomtey grid
//
// the map stores one tile index per cell (-1  = empty). Whether a tile "blocks"
//movement is a property of the tile index, not  of the cell, so therer is a
//single lookup table shared by every cell using  that tile/. That means flipping
//a tile from "solid" to "passable" any wherer in the game is on flag write
//
// Out-of-bounds policy:
// x < 0    -> solid (invisible wall at the start of the level)
// x >= columns   -> empty (you can walk off the right end)
// y < 0   -> empty  (room above the level for high jumps)
// y >= rows  -> empty  (falling out the bottom kills you)

#include <vector>
#include "../core/Math.h"

namespace mario{
	class TileMap {
		public:
			static constexpr int kTileSize = 16;

			void rest(int columns, int rows, int tileCount);

			void set(int x, int y, int tile);
			int at(int x, int y) const;

			void setSolid(int tileIndex, bool solid);
			bool isSolidTile(int tileIndex) const;
			bool isSolid(int x, int y) const;

			///Solid test for a world-sapce pixel position
			bool isSolidAtPixel(float px, float py) const;

			///True when the cell exists and is not empty
			bool occupied(int x, int y) const;


			///Find the first solid row at or below  "startY" in column "x"
			///Return -1 if the column is empty all the way down
			int groundBelow(int x, int startY) const;

			int columns() const {return columns_;}
			int rows() const {return rows_;}
			float widthPx() const {return static_cast<float>(columns_ * kTileSize);}
			float heightPx() const {return static_cast<float>(rows_ * kTileSize);}


			///Lowst row that contains a solid tile, used to bound the camera so the
			///player never sees the empty padding below the stage.
			int lastSolidRow() const {return lastSolidRow_;}

			private:
				int columns_{};
				int rows_{};
				int lastSolidRow_{};
				std::vector<int> tiles_;
				std::vector<bool> solidFlags_;
	};
} // namespace mrio