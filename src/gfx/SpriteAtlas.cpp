#include "../gfx/SpriteAtlas.h"

#include <SDL2/SDL_render.h>
#include <cmath>
#include <fstream>

namespace mario {
	bool SpriteAtlas::load(SDL_Renderer* renderer, const std::string& prefix,
		std::string& error){
			if(!texture_.load(renderer, prefix + ".png", error)){
				return false;
			}
			const  std::string tablePath = prefix + ".txt";
			std::ifstream table(tablePath);
			if(!table){
				error = "could not open sprite table '" + tablePath + "'";
				return false;
			}
			frames_.clear();
			std::string keyword;
			while(table >> keyword){
				if(keyword != "frame"){
					//Skip anything we do not understand rather than failing, so
					// comments and future fields are harmless.
					std::string rest;
					std::getline(table, rest);
					continue;
				}

				std::string name;
				int x = 0, y = 0, w = 0, h = 0;
				if(!(table >> name >> x >> y >> w >> h)){
					break;
				}
				Frame frame;
				frame.src.x = x;
				frame.src.y = y;
				frame.src.w = w;
				frame.src.h = h;
				frames_.emplace(std::move(name), frame);
			}
			if(frames_.empty()){
				error = "sprite table '" + tablePath + "' contained no frames";
				return false;
			}
			return true;
		}
		const SpriteAtlas::Frame* SpriteAtlas::find(const std::string& name) const {
			const auto it = frames_.find(name);
			return it == frames_.end() ? nullptr : &it->second;
		}
		bool SpriteAtlas::has(const std::string& name) const {
			return frames_.find(name) != frames_.end();
		}

		Vec2 SpriteAtlas::frameSize(const std::string& name) const{
			const Frame* frame = find(name);
			if(frame == nullptr){
				return Vec2(0.0F, 0.0F);
			}
			return Vec2(static_cast<float>(frame->src.w), static_cast<float>(frame->src.h));
		}
		void SpriteAtlas::draw(SDL_Renderer* renderer, const std::string& name, float x,
			float y, bool flipX, const Tint& tint) const {
				const Frame* frame = find(name);
				if(frame == nullptr){
					return;
				}
				drawScaled(renderer, name, x, y, static_cast<float>(frame->src.w),
					static_cast<float>(frame->src.h), flipX, tint);
			}
		void SpriteAtlas::drawScaled(SDL_Renderer* renderer, const std::string& name,
			float x, float y, float w, float h, bool flipX, const Tint& tint)const{
				const Frame* frame = find(name);
				if(frame == nullptr){
					return;
				}
				SDL_Rect src = frame->src;

				SDL_Rect dst{};
				dst.x = static_cast<int>(std::lround(x));
				dst.y = static_cast<int>(std::lround(y));
				dst.w = static_cast<int>(std::lround(w));
				dst.h = static_cast<int>(std::lround(h));

				if(!tint.isIdentity()){
					SDL_SetTextureColorMod(texture_.handle(), tint.r, tint.g, tint.b);
					SDL_SetTextureAlphaMod(texture_.handle(), tint.a);
				}

				//SDL_RendererCopyEx with a horizontal flip around the destination center
				const double angle = 0.0;
				SDL_Point center{dst.w /2, dst.h / 2};
				SDL_RendererFlip flip = flipX ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE;

				SDL_RenderCopyEx(renderer, texture_.handle(), &src, &dst, angle, &center, flip);

				if(!tint.isIdentity()){
					SDL_SetTextureColorMod(texture_.handle(), 255, 255, 255);
					SDL_SetTextureAlphaMod(texture_.handle(), 255);
				}
			}

} // namespace mario
