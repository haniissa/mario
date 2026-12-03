#pragma once
//----------------------------------------------------------------------
// @file BitmapFont.h  -- 5x7 pixel font drawn with SDL primitives
//
// The HUD needs about twenty glyphs, so puliing in SDL_ttf  and hunting for a
// .ttf an disk would be overkill (and modern anti-alised font wourld look)
// wrong next to 16x16 tiles anyway). Instead the glyphs are defined here as
// text and rasterised into rectangles.
//
// Each glyph is five columns wide and seven rows tall, stored as single
// string with rows separated by "/". "1" means "set this pixel"
// ----------------------------------------------------------------------
#include <SDL2/SDL.h>
#include <string>
#include "../core/Math.h"

namespace mario {
	class BitmapFont{
		public:
			static constexpr int kGlyphWidth = 5;
			static constexpr int kGlyphHeight = 7;
			static constexpr int kAdvance = 6; // glyph width + 1px gap


			///Width in pixels that "that" will occupy when drawn at "scale"
			static int measure(const std::string& text, int scale = 1);

			///Draw "text" with its top-left at (x, y). Unknown  characters render as
			///blank so a typo in a HUD string never crashes or draws garbage.
			static void draw(SDL_Renderer* renderer, const std::string& text, float x,
			 		float y, int scale, SDL_Color color);

			///Draw with a 1px drop shadow, which keeps the HUD readable over both the
			/// bright sky and the dark ground.
			static void drawShadowed(SDL_Renderer* renderer, const std::string& text,
				float x, float y, int scale, SDL_Color color);
		private:
			///Returns nullptr for unsupported characters
			static const char* glyph(char c);
	};
} // namespace mario
