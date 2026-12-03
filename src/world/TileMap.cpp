#include "../world/TileMap.h"
#include <algorithm>
#include <cmath>

namespace mario{
	void TileMap::rest(int column, int rows, int tileCount){
		columns_ = std::max(0, column);
		rows_ = std::max(0, rows);
		tiles_.assign(static_cast<std::size_t>(columns_) * static_cast<std::size_t>(rows_), -1);
		solidFlags_.assign(static_cast<std::size_t>(std::max(0, tileCount)), false);
		lastSolidRow_ = rows_ - 1;
	}

	void TileMap::set(int x, int y, int tile){
		if(x < 0 or y < 0 or x>= columns_ or y >= rows_){
			return;
		}
		tiles_[static_cast<std::size_t>(y * columns_ + x)] = tile;
	}
	 int TileMap::at(int x, int y) const {
		if(x < 0 or  y < 0 or x >= columns_ or  y >= rows_){
			return -1;
		}
		return tiles_[static_cast<std::size_t>(y * columns_ + x)];
	 }

	 void TileMap::setSolid(int tileIndex, bool solid){
		if(tileIndex < 0 or  tileIndex >= static_cast<int>(solidFlags_.size())){
			return;
		}
		solidFlags_[static_cast<std::size_t>(tileIndex)] = solid;


		//Kepp the "lowest solid row " hint up to date so the camera statys bunded
		if(solid){
			for(int y = rows_ - 1; y >= 0;--y){
				bool found = false;
				for(int x = 0; x < columns_; ++x){
					if(at(x, y) == tileIndex){
						found = true;
						break;
					}
				}
				if(found){
					lastSolidRow_ = std::max(lastSolidRow_, y);
					break;
				}
			}
		}
	 }

	 bool TileMap::isSolidTile(int tileIndex) const {
		if(tileIndex < 0 or tileIndex >= static_cast<int>(solidFlags_.size())){
			return false;
		}
		return solidFlags_[static_cast<std::size_t>(tileIndex)];
	 }

	 bool TileMap::isSolid(int x, int y) const {
		if(x < 0) {
			return true;
		}
		if(y < 0 or x >= columns_ or y >= rows_){
			return false;
		}
		return isSolidTile(tiles_[static_cast<std::size_t>(y * columns_ + x)]);
	 }
	 bool TileMap::isSolidAtPixel(float px, float py) const {
		return isSolid(static_cast<int>(std::floor(px / kTileSize)),
		static_cast<int>(std::floor(py / kTileSize)));
	 }
	 bool TileMap::occupied(int x, int y) const {return at(x, y) >= 0;}

	 int TileMap::groundBelow(int x, int startY) const {
		for(int y = std::max(0, startY);  y < rows_; ++y){
			if(isSolid(x, y)){
				return y;
			}
		}
		return -1;
	 }

} // namespace mario