#pragma once

//----------------------------------------------------
// @file Effect.h -- short-lived, non-interactive visuals.
//
// These never collide with anything. they exist purely so actions read clearly:
// a brick that breaks throws four chunks a stomped enemy puffs, a collected
// coin floats a score value upward.
// ---------------------------------------------------
#include <SDL2/SDL_render.h>
#include <string>
#include "Entity.h"

namespace mario{
	///Floating "+100" style score text that drifts up and fades out
	class ScorePopup : public Entity {
		public:
			ScorePopup(const Vec2& origin, int amount);
			void update(float dt, World& world) override;
			void draw(SDL_Renderer* renderer, const Camera& camera,
				const SpriteAtlas& atlas) const override;
			EntityKind kind() const override{return EntityKind::ScorePopup;}
		private:
			std::string text_;
			float life_{0.0F};
	};
	///One flying chunk of a broken brick.
	class BrickChunk : public Entity{
		public:
			BrickChunk(const Vec2& origin, float vx, float vy);
			void update(float dt, World& world) override;
			void draw(SDL_Renderer* renderer, const Camera& camera,
				const SpriteAtlas& atlas) const override;
			EntityKind kind() const override {return EntityKind::Debris;}
		private:
			float spin_{0.0F};
	};

	///A small puff of smke, used when a fireball fizzles against a wall
	class Poof: public Entity{
		public:
			explicit Poof(const Vec2& origin);
			void update(float dt, World& world) override;
			void draw(SDL_Renderer* renderer, const Camera& camera,
				const SpriteAtlas& atlas) const override;
			EntityKind kind() const override{return EntityKind::Debris; }
		private:
			float life_ = 0.0F;
	};
	///Spawns the four chunks of a broken brick.
	void spawnBrickDebris(World& world, const Vec2& tileCenter);
}//namespace mario
