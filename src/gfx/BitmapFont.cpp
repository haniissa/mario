#include "../gfx/BitmapFont.h"
#include "SDL_render.h"

#include <cctype>
#include <cmath>
#include <unordered_map>

namespace mario {
	namespace {
		//5 wide x  7 tall, rows separated by "/" .
		const std::unordered_map<char, const char*> kGlyphs = {
			// A plain oval. This started life as a slashed zero, which looked tidy at
	    	// 3x zoom but at the size the HUD actually draws (1x, with a drop shadow)
	    	// read as an 8 or a 9 -- a score of 000499 looked like 999499.
	    	{'0', "01110/10001/10001/10001/10001/10001/01110"},
	    	{'1', "00100/01100/00100/00100/00100/00100/01110"},
	    	{'2', "01110/10001/00001/00010/00100/01000/11111"},
	    	{'3', "11111/00010/00100/00010/00001/10001/01110"},
	    	{'4', "00010/00110/01010/10010/11111/00010/00010"},
	    	{'5', "11111/10000/11110/00001/00001/10001/01110"},
	    	{'6', "00110/01000/10000/11110/10001/10001/01110"},
	    	{'7', "11111/00001/00010/00100/01000/01000/01000"},
	    	{'8', "01110/10001/10001/01110/10001/10001/01110"},
	    	{'9', "01110/10001/10001/01111/00001/00010/01100"},

	    	{'A', "01110/10001/10001/11111/10001/10001/10001"},
	    	{'B', "11110/10001/10001/11110/10001/10001/11110"},
	    	{'C', "01110/10001/10000/10000/10000/10001/01110"},
	    	{'D', "11100/10010/10001/10001/10001/10010/11100"},
	    	{'E', "11111/10000/10000/11110/10000/10000/11111"},
	    	{'F', "11111/10000/10000/11110/10000/10000/10000"},
	    	{'G', "01110/10001/10000/10111/10001/10001/01111"},
	    	{'H', "10001/10001/10001/11111/10001/10001/10001"},
	    	{'I', "01110/00100/00100/00100/00100/00100/01110"},
	    	{'J', "00111/00010/00010/00010/00010/10010/01100"},
	    	{'K', "10001/10010/10100/11000/10100/10010/10001"},
	    	{'L', "10000/10000/10000/10000/10000/10000/11111"},
	    	{'M', "10001/11011/10101/10101/10001/10001/10001"},
	    	{'N', "10001/11001/10101/10011/10001/10001/10001"},
	    	{'O', "01110/10001/10001/10001/10001/10001/01110"},
	    	{'P', "11110/10001/10001/11110/10000/10000/10000"},
	    	{'Q', "01110/10001/10001/10001/10101/10010/01101"},
	    	{'R', "11110/10001/10001/11110/10100/10010/10001"},
	    	{'S', "01111/10000/10000/01110/00001/00001/11110"},
	    	{'T', "11111/00100/00100/00100/00100/00100/00100"},
	    	{'U', "10001/10001/10001/10001/10001/10001/01110"},
	    	{'V', "10001/10001/10001/10001/10001/01010/00100"},
	    	{'W', "10001/10001/10001/10101/10101/11011/10001"},
	    	{'X', "10001/10001/01010/00100/01010/10001/10001"},
	    	{'Y', "10001/10001/01010/00100/00100/00100/00100"},
	    	{'Z', "11111/00001/00010/00100/01000/10000/11111"},

	    	{'-', "00000/00000/00000/11111/00000/00000/00000"},
	    	{'_', "00000/00000/00000/00000/00000/00000/11111"},
	    	{'.', "00000/00000/00000/00000/00000/01100/01100"},
	    	{',', "00000/00000/00000/00000/01100/01100/01000"},
	    	{'!', "00100/00100/00100/00100/00100/00000/00100"},
	    	{'?', "01110/10001/00001/00110/00100/00000/00100"},
	    	{':', "00000/01100/01100/00000/01100/01100/00000"},
	    	{'/', "00001/00010/00010/00100/01000/01000/10000"},
	    	{'*', "00000/10101/01110/11111/01110/10101/00000"},
	    	{'+', "00000/00100/00100/11111/00100/00100/00000"},
	    	{'x', "00000/10001/01010/00100/01010/10001/00000"},
		};
	}
	const char* BitmapFont::glyph(char c){
		const char upper = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
		const auto it = kGlyphs.find(upper);
		return it == kGlyphs.end() ? nullptr : it->second;
	}

	int BitmapFont::measure(const std::string& text, int scale){
		if(text.empty()){
			return 0;
		}
		//Every character advances the same amount, including spaces, minus the
		// trailing gap so the width is exact
		return static_cast<int>(text.size()) * kAdvance * scale - scale;
	}

	void BitmapFont::draw(SDL_Renderer* renderer, const std::string& text, float x, float y, int scale, SDL_Color color){
		if(renderer == nullptr or scale < 1){
			return;
		}
		SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
		SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);

		const float s = static_cast<float>(scale);
		float penX = x;

		for(char c : text){
			const char* pattern = glyph(c);
			if(pattern != nullptr){
				int row = 0;
				int col = 0;
				for(const char* p = pattern; *p != '\0'; ++p){
					if(*p == '/'){
						++row;
						col = 0;
						continue;
					}
					if(*p == '1'){
						SDL_Rect pixel{};
						pixel.x = static_cast<int>(std::lround(penX + col * s));
						pixel.y = static_cast<int>(std::lround(y + row * s));
						pixel.w = scale;
						pixel.h = scale;
						SDL_RenderFillRect(renderer, &pixel);
					}
					++col;
				}
			}
			penX += kAdvance * s;
		}
	}

	void BitmapFont::drawShadowed(SDL_Renderer* renderer, const std::string& text, float x, float y, int scale, SDL_Color color){
		const SDL_Color shadow{0,0,0,190};
		draw(renderer, text, x + scale, y + scale, scale, shadow);
		draw(renderer, text, x, y, scale, color);
	}

} // namespace mrio
