#include "../world/Collision.h"
#include <cmath>

namespace mario {
	namespace {
		constexpr float kTS = static_cast<float>(TileMap::kTileSize);

		int tileFloor(float v) {return static_cast<int>(std::floor(v / kTS));}
	} //namespace

	CollisionResult moveAndCollide(const TileMap& map, Vec2& position, Vec2& velocity,
		const Vec2& size, float dt){
			CollisionResult result;

		///horizontal-----------------------------------
		position.x += velocity.x * dt;
		if(velocity.x != 0.0F){
			const int top = tileFloor(position.y);
			const int bottom = tileFloor(position.y + size.y - 1.0F);

			if(velocity.x > 0.0F){
				const int right  = tileFloor(position.x + size.x - 1.0F);
				for(int ty = top; ty <= bottom; ++ty){
					if(map.isSolid(right, ty)){
						position.x = static_cast<float>(right)  * kTS - size.x;
						velocity.x = 0.0F;
						result.hitRight = true;
						break;
					}
				}
			}else{
				const int left = tileFloor(position.x);
				for(int ty = top; ty <= bottom; ++ty){
					if(map.isSolid(left, ty)){
						position.x = static_cast<float>(left + 1) * kTS;
						velocity.x = 0.0F;
						result.hitLeft = true;
						break;
					}
				}
			}
		}
		//------------vertial -----------------------------
		position.y += velocity.y * dt;
		if(velocity.y != 0.0F){
			const int left = tileFloor(position.x);
			const int right = tileFloor(position.x + size.x - 1.0F);

			if(velocity.y > 0.0F){
				const int bottom = tileFloor(position.y + size.y - 1.0F);
				for(int tx = left; tx <= right; ++tx){
					if(map.isSolid(tx, bottom)){
						position.y = static_cast<float>(bottom) * kTS - size.y;
						velocity.y = 0.0F;
						result.landed = true;
						result.tileX = tx;
						result.tileY = bottom;
						break;
					}
				}
			}else{
				const int top = tileFloor(position.y);
				for(int tx = left; tx <= right; ++tx){
					if(map.isSolid(tx, top)){
						position.y = static_cast<float>(top + 1) * kTS;
						velocity.y = 0.0F;
						result.hitCeiling= true;
						result.tileX = tx;
						result.tileY = top;
						break;
					}
				}
			}
		}
		return result;
	}
	 bool overlapSolid(const TileMap& map, const Vec2& position, const Vec2& size){
			const int left = tileFloor(position.x);
			const int right = tileFloor(position.x + size.x - 1.0F);
			const int top = tileFloor(position.y);
			const int bottom = tileFloor(position.y + size.y - 1.0F);

			for(int ty{top}; ty <= bottom; ++ty){
				for(int tx{left}; tx <= right; ++tx){
					if(map.isSolid(tx, ty)){
						return true;
					}
				}
			}
			return false;
		}
		bool isOnGround(const TileMap &map, const Vec2 &position, const Vec2 &size,
			float probe){
				const int left = tileFloor(position.x);
				const int right = tileFloor(position.x + size.x - 1.0F);
				const int below = tileFloor(position.y + size.y -  1.0F + probe);

				for(int tx{left}; tx <= right; ++tx){
					if(map.isSolid(tx, below)){
						return true;
					}
				}
				return false;
			}

} // namespace mario
