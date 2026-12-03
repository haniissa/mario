#pragma once
//--------------------------------------------------
// @file Player.h --- Mario
// Physics are tuned to feel like SMB3 rather than to be physically accurate:
//
// 	* separate walk and run top speeds, chosen by holding the run button
//  * acceleration in the air is weaker than on the ground, so you commit to a
// 	jump rather than steering freely mid-flight,
// * a variable-height jump, implemented by clamping upward velocity the
// moment the button is released,
// * coyote time and jump buffering, so a jump still registers if you press
// slightly early or slightly late. These two are the single biggest
// contributors to "feels responsive"
//
// Power states change the hitbox: small Mario is 12X15, big Mario is 12x24
// --------------------------------------------------------

#include <SDL2/SDL_render.h>
#include <string>

#include "../core/Input.h"
#include "../entity/Entity.h"

namespace mario{
	class World;

	enum class PowerState {Small, Big, Fire};
	class Player : public Entity{
		public:
			Player();

			void update(float dt, World& world) override;
			void draw(SDL_Renderer* renderer, const Camera& camera,
				const SpriteAtlas& atlas) const override;
			EntityKind kind() const override{return EntityKind::Player;}

			///Latch this frame's input. Called by World before update()
			void setInput(float axis, bool runHeld, bool jumpHeld, bool jumpPresse,
				bool firePressed);

			///Grow, or upgrade to fire, Plays a brief freeze-frame like the original
			void powerUp(PowerState target, World& world);

			///Take a hit: big -> small,  small -> death. No-op while invincible.
			void takeDamage(World& world);

			///Immediate death, ignoring power state.
			void kill(World& world);

			///Grant temporary invincibility (Starman)
			void grantStar() {starTimer_ = kStarDurationSeconds;}

			///Bounce upward, e.g. after stomping an enemy.
			void bounce(float speed);

			PowerState power() const {return power_;}
			bool dead() const {return dead_;}
			bool starPowered() const {return starTimer_ > 0.0F;}
			bool invincible() const {return starTimer_ > 0.0F;}
			bool transforming() const {return transformTimer_ > 0.0F;}
			bool onGround() const {return onGround_;}

			///How for ahead of the player the camera should look, in pixels.
			float cameraLookAhead() const;

			///Sprite name for the current pase, used by the death animation too.
			std::string currentSprite() const {return currentFrame_;}

		private:
			///Duration of Starman invincibility, in seconds
			static constexpr float kStarDurationSeconds = 10.0F;

			void updateAnimation(float dt);
			void updateSizeforPower();
			void shootFireball(World& world);
			std::string chooseFrame() const;

			PowerState power_ = PowerState::Small;

			//Latched input for this frame
			float inputAxis_ = 0.0F;
			bool runHeld_ = false;
			bool jumpHeld_  = false;
			bool jumpPressed_ = false;
			bool firePressed_ = false;

			bool dead_ = false;
			bool onGround_ = false;
			bool jumpAscending_ = false;

			float coyoteTimer_ = 0.0F;
			float jumpBufferTimer_ = 0.0F;
			float invulnTimer_ = 0.0F;
			float starTimer_ = 0.0F;
			float transformTimer_ = 0.0F;
			float fireCooldown_ = 0.0F;
			float skidTimer_ = 0.0F;
			float walkCycle_ = 0.0F;
			float deathTimer_ = 0.0F;

			std::string currentFrame_;
	};
}// namespace mario
