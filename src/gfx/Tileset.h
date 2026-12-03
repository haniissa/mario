#pragma once

//--------------------------------------------
// @file Tileset.h -- the level tile atlas
// column = N % columns
// row =  N / columns
// Tile index -1 means "empty" and is never drawn
//--------------------------------------------
#include <SDL2/SDL.h>
#include <SDL2/SDL_render.h>
#include <string>
//files
#include "../core/Texture.h"

namespace mario{
	class Tileset {
		public:
			static constexpr int kTileSize =  16;
			///`atlasPrefix` is a path without the extension, e.g
			/// "assets/tilesets/smb3_grass" loads "<prefix>"_atlas.png
			bool load(SDL_Renderer* renderer, const std::string& atlasPrefix, int columns,
				std::string& error);

			//Draw tile "index" with its top-left corner at (x, y) in screen pixels
			void draw(SDL_Renderer* renderer, int index, float x, float y) const;


			//Draw with an explicit destination size (used by the debug overlay).
			void drawScaled(SDL_Renderer* renderer, int index, float x, float y, float w,
				float h) const;

			//Draw with a colour tint, used to flash blocks that werer hit
			void drawTinted(SDL_Renderer* renderer, int index, float x, float y, Uint8 r,
				Uint8 g, Uint8 b) const;

			bool valid() const {return texture_.valid();}
			int columns() const {return columns_;}
			int count() const {return count_;}
		private:
			void sourceRect(int index, SDL_Rect& out) const;

			Texture texture_;
			int columns_ = 1;
			int count_ = 0;
	};
}
