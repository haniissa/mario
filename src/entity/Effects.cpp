#include "Effects.h"
#include <SDL2/SDL_render.h>
#include <SDL2/SDL_stdinc.h>
#include <cmath>
#include <memory>
#include <string>

#include "Entity.h"
#include "game/World.h"
#include "../gfx/BitmapFont.h"


namespace mario{

	//----------------------------------------------------------------------
	// ScorePopup
	//----------------------------------------------------------------------
	ScorePopup::ScorePopup(const Vec2& origin, int amount){
		position = origin;
		size = Vec2(16.0f, 8.0F);
		velocity = Vec2(0.0F, -34.0F);
		text_ = std::to_string(amount);
		drawOrder = 90;
		despawnWhenFallen = false;
	}

	void ScorePopup::update(float dt, World& world){
		(void)world;
		life_ += dt;
		position += velocity * dt;
		velocity.y += 20.0F * dt;  /// gentle deceleration  of the rise
		if(life_ > 0.9F){
			alive = false;
		}
	}
	void ScorePopup::draw(SDL_Renderer* renderer, const Camera& camera, const SpriteAtlas& atlas) const {
		(void)atlas;
		//Fade out over the last third of its life.
		const float t = clampf(life_ / 0.9F, 0.0f, 1.0F);
		const Uint8 alpha = static_cast<Uint8>(255.0F * (1.0F - std::max(0.0F, (t - 0.6F) / 0.4F)));

		const Vec2 screen = camera.worldToScreen(position);
		const SDL_Color white{255, 255, 255, alpha};
		BitmapFont::drawShadowed(renderer, text_, screen.x, screen.y, 1, white);
	}
	//---------------------------------------------------------------
	// BrickChunk
	//---------------------------------------------------------------
	BrickChunk::BrickChunk(const Vec2& origin, float vx, float vy){
		position = origin;
		size = Vec2(8.0F, 8.0F);
		velocity = Vec2(vx, vy);
		drawOrder = 85;
		despawnWhenFallen = false;
	}

	void BrickChunk::update(float dt, World& world){
		(void)world;
		spin_ +=dt * 10.0F;
		velocity.y += 1400.0F * dt;
		position += velocity * dt;
		if(position.y > world.map().heightPx() + 64.0F){
			alive = false;
		}
	}
	void BrickChunk::draw(SDL_Renderer* renderer, const Camera& camera, const SpriteAtlas& atlas) const {
		const Vec2 screen = camera.worldToScreen(position);
		//alternate the flip os the chunks look like they are thumbling.
		const bool flip = (static_cast<int>(spin_) % 2) != 0;
		atlas.draw(renderer, "brick_chunk", screen.x, screen.y, flip);
	}

	void spawnBrickDebris(World& world, const Vec2& tileCenter){
		const Vec2 origin(tileCenter.x - 4.0F, tileCenter.y  - 4.0F);
		world.add(std::make_unique<BrickChunk>(origin, -90.0F, -260.0F));
		world.add(std::make_unique<BrickChunk>(Vec2(origin.x + 8.0F, origin.y),
			-40.0F, -320.0F));
		world.add(std::make_unique<BrickChunk>(Vec2(origin.x, origin.y + 8.0f),
			40.0f, -300.0F));
		world.add(std::make_unique<BrickChunk>(Vec2(origin.x + 8.0F, origin.y + 8.0f),
			90.0F, -250.0F));
	}
	//----------------------------------------------
	//Poof
	//---------------------------------------------
	Poof::Poof(const Vec2& origin){
		position = origin;
		size = Vec2(8.0F, 8.0F);
		drawOrder = 88;
		despawnWhenFallen = false;
	}
	void Poof::update(float dt, World& world){
		(void)world;
		life_ += dt;
		if(life_ > 0.25F)
			alive = false;
	}

	void Poof::draw(SDL_Renderer* renderer, const Camera& camera, const SpriteAtlas& atlas) const{
		(void)renderer;
		(void)camera;
		(void)atlas;
  // Intentionally invisible: the fireball simply disappears. Kept as an
    // entity so a real particle can be dropped in later without touching
    // Fireball's logic.
	}
}
