#include "../gfx/Tileset.h"
#include <SDL2/SDL_render.h>
#include <cmath>

namespace mario {
	bool Tileset::load(SDL_Renderer* renderer, const std::string& atlasPrefix,
		int columns, std::string& error){
			if(columns <= 0){
				error = "tileset column count must be psition";
				return false;
			}
			if(!texture_.load(renderer, atlasPrefix + "_atlas.png", error)){
				return false;
			}

			columns_ = columns;
			count_ = (texture_.width() / kTileSize) * (texture_.height() / kTileSize);
			return true;
		}
		void Tileset::sourceRect(int index, SDL_Rect& out) const {
			out.x = (index % columns_) * kTileSize;
			out.y = (index / columns_) * kTileSize;
			out.w = kTileSize;
			out.h = kTileSize;
		}
		void Tileset::draw(SDL_Renderer* renderer, int index, float x, float y) const{
			if(index < 0  or index >= count_){
				return;
			}
			SDL_Rect src{};
			sourceRect(index, src);

			SDL_Rect dst{};
			//std::lround keeps tiles on whole pixels, truncation would drift the grid.
			dst.x = static_cast<int>(std::lround(x));
			dst.y = static_cast<int>(std::lround(y));
			dst.w = kTileSize;
			dst.h = kTileSize;

			SDL_RenderCopy(renderer, texture_.handle(), &src, &dst);
		}
		void Tileset::drawScaled(SDL_Renderer* renderer, int index, float x, float y,
			float w, float h) const{
				if(index < 0 or index >= count_){
					return;
				}
				SDL_Rect src{};
				sourceRect(index, src);

				SDL_Rect dst{};
				dst.x = static_cast<int>(std::lround(x));
				dst.y = static_cast<int>(std::lround(y));
				dst.w = static_cast<int>(std::lround(w));
				dst.h = static_cast<int>(std::lround(h));

				SDL_RenderCopy(renderer, texture_.handle(), &src, &dst);
			}

			void Tileset::drawTinted(SDL_Renderer* renderer, int index, float x, float y,
				Uint8 r, Uint8 g, Uint8 b) const {
					if(index < 0 or index >= count_){
						return;
					}

					SDL_SetTextureColorMod(texture_.handle(),  r,  g,  b);
					draw(renderer, index, x, y);
					SDL_SetTextureColorMod(texture_.handle(), 255, 255, 255);
				}
}// namespace mario
