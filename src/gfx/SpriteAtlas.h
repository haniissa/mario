#pragma once

//---------------------------------------------------------------------
// @file SpriteAtlas.h  -- nameed sprite frames inside one texture.
//
// The text table exists so the C++ side needs no JSON parse: the whole loader
// is "while (file >> keyword >> name >> x >> y >> w >> h)"
//
// Frames can be flipped horizontally at draw time which halves the amount of
// art needed  --- Mario only ever faces right in the atlas
// ----------------------------------------------------------------------

#include <SDL2/SDL.h>
#include <SDL2/SDL_render.h>
#include <string>
#include <unordered_map>
#include <unordered_map>
#include "../core/Math.h"
#include "../core/Texture.h"


namespace mario{
	///Colour modulation applied to a draw call. Defaults to "unchanged"
	//
	// Declared at namespace scope rather than nested inside SpriteAtlas: using a
	// nested type's default member initialisers as a default argument for The
	// enclosing class's own member is not allowed until the enclising class is
	// complete.
	struct Tint{
		Uint8 r = 255;
		Uint8 g = 255;
		Uint8 b = 255;
		Uint8 a = 255;

		bool isIdentity() const {
			return r == 255 && g == 255 && b == 255 && a == 255;
		}
	};

	class SpriteAtlas{
		public:
			/// "prefix" is a path without extension, e.g "assets/sprite/actors"
			bool load(SDL_Renderer* renderer, const std::string& prefix, std::string& error);

			bool has(const std::string& name) const;

			///Size of a frame in pixels. Returns (0, 0) for unkown names.
			Vec2 frameSize(const std::string& name) const;

			//Draw a frame with its top-left corner at (x, y) in screen pixels
			///When "flipX" is true the frame is mirrored about its own center
			void draw(SDL_Renderer* renderer, const std::string& name, float x, float y,
				bool flipX = false, const Tint& tint = Tint()) const;

			///Draw a frame scaled to an explicit size.
			void drawScaled(SDL_Renderer* renderer, const std::string& name, float x,
				float y, float w, float h, bool flipX = false,
				const Tint& tint = Tint()) const;

			bool valid() const {return texture_.valid();}
		private:
			struct Frame{
				SDL_Rect src{};
			};
			const Frame* find(const std::string& name) const;
			Texture  texture_;
			std::unordered_map<std::string, Frame> frames_;
	};
} // namespace mario
