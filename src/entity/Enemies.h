#pragma once

//---------------------------------------------------
// @file Enemies.h   Goomba, Koopa Troopa and the Koopa shell
// Goomba: walks, turns at walls, and never wlks off aledge
// Loopa: walks and turns at both walls and ledges, so it stays on its platform.
// 		Stomping one leaves a Shell behind
// shell: insert until the player kicks it, then it slides fast and bowls  over
// 		any other  enemy it touches
//

#include "Entity.h"
#include <SDL2/SDL_render.h>

namespace mario{
	class Goomba: public Enemy{
		public:
			Goomba();

			void update(float dt, World& world) override;
			void draw(SDL_Renderer* renderer, const Camera& camera,
				const SpriteAtlas& atlas) const override;
			EntityKind kind() const override{return EntityKind::Goomba;}
			bool onStomped(World& world) override;
		protected:
			float walkSpeed() const override{return 45.0F;}
			void updateAnimation(float dt) override;
		private:
			bool squashed_ = false;
			float squashTimer_ = 0.0f;
			float animTime_ = 0.0F;
	};
	class Koopa: public Enemy{
		public:
			Koopa();
			void update(float dt, World& world) override;
			void draw(SDL_Renderer* renderer, const Camera& camera, const SpriteAtlas& atlas) const override;
			EntityKind kind() const override {return EntityKind::Koopa;}
			bool stompable() const override{return true;}
			bool onStomped(World& world) override;
		protected:
			float walkSpeed() const override {return 40.0F;}
			TurnPolicy turnPolicy() const override {return TurnPolicy::ReverseAtWallAndLedge;}
			void updateAnimation(float dt) override;
		private:
			float animeTime_ = 0.0F;
	};
	///The shell a stomped Koopa leaves behind.
	class Shell : public Enemy{
		public:
			explicit Shell(const Vec2& origin, bool facingLeft);
			void update(float dt, World& world) override;
			void draw(SDL_Renderer* renderer, const Camera& camera, const SpriteAtlas& atlas) const override;
			EntityKind kind() const override {return EntityKind::Shell;}
			bool stompable() const override {return true;}
			bool onStomped(World& world)override;
			void onPlayerTouch(World& world) override;
			bool moving() const {return  moving_;}
			///send the shell sliding in `direction` (-1 left, + right).
			void kick(float direction);
		protected:
			float walkSpeed() const override{return moving_ ? 210.0f : 0.0F;}
			void updateAnimation(float dt) override {(void)dt;}
			float gravity() const override {return 900.0F;}
		private:
			bool moving_ = false;
			float wakeTimer_ = 0.0F;  //stopes on instant re-hit after stomping
			float animTime_ = 0.0F;
	};
} // namespace mario
