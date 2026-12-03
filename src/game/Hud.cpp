#include "../game/Hud.h"

#include <SDL2/SDL_blendmode.h>
#include <SDL2/SDL_render.h>
#include <cmath>
#include <string>

#include <fmt/format.h>
#include <sys/types.h>
#include "../gfx/BitmapFont.h"

namespace mario {

	namespace {
		const SDL_Color kWhite{255, 255, 255, 255};
		const SDL_Color kYellow{255, 220, 90, 255};

		///Zero-pad an intger to "width" digits e.g 42 -> "0000042"
		std::string pad(int value, int width){
			return fmt::format("{:0{}}", value, width);
		}
	}// namespace

	void Hud::draw(SDL_Renderer* renderer, const World& world, float viewWidth){
	constexpr int kScale = 1;
	constexpr float kTop = 6.0F;
	constexpr float kRowGap = 11.0F;


	//--------------left column: score ------------------------
	BitmapFont::drawShadowed(renderer, "MARIO", 8.0F, kTop, kScale, kWhite);
	BitmapFont::drawShadowed(renderer, pad(world.score(), 6), 8.0F, kTop + kRowGap, kScale, kWhite);


	//--------middle: coins collected --------------------------------
	const std::string coinText = fmt::format("x{:02d}", world.coinCount());
	const float coinX = viewWidth * 0.36F;
	BitmapFont::drawShadowed(renderer, coinText, coinX, kTop + kRowGap, kScale, kYellow);

	//A little spinning coin icon above the counter.
	const int frame = static_cast<int>(world.timeLeft() * 8.0F) % 4;
	(void)frame;

	//---------------right: world and time --------------------------
	const std::string worldText = "WORLD";
	const float worldX = viewWidth * 0.62F;
	BitmapFont::drawShadowed(renderer, worldText, worldX, kTop, kScale, kWhite);
	BitmapFont::drawShadowed(renderer, world.levelLabel(), worldX, kTop + kRowGap, kScale, kWhite);

	const std::string timeLabel = "TIME";
	const float timeX = viewWidth - 8.0F - static_cast<float>(BitmapFont::measure("000", kScale));
	BitmapFont::drawShadowed(renderer, timeLabel, timeX - 22.0F, kTop, kScale, kWhite);

	//--------------lives -------------------------------------
	const std::string livesText = fmt::format("LIVES {}", world.lives());
	BitmapFont::drawShadowed(renderer, livesText, viewWidth - 8.0F - static_cast<float>(BitmapFont::measure(livesText, kScale)),
		kTop + kRowGap * 2.0F, kScale, kWhite);
}

void Hud::drawBanner(SDL_Renderer* renderer, const std::string& line1,
	const std::string& line2, float viewWidth, float viewHeight){
		constexpr int kScale = 3;

		//dim the whole screen so the text reads against any background.
		SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
		SDL_SetRenderDrawColor(renderer, 0, 0, 0, 170);
		SDL_Rect full{0, 0, static_cast<int>(viewWidth), static_cast<int>(viewHeight)};
		SDL_RenderFillRect(renderer, &full);

		const float y = viewHeight * 0.42F;

		if(!line1.empty()){
			const float x = (viewWidth - BitmapFont::measure(line2, kScale)) * 0.5F;
			BitmapFont::drawShadowed(renderer, line1, x, y, kScale, kWhite);
		}
		if(!line2.empty()){
			const float x = (viewWidth - BitmapFont::measure(line2, kScale))* 0.5F;
			BitmapFont::drawShadowed(renderer, line2, x, y + 26.0f, kScale, kYellow);
		}
	}
}// namespace mario