#pragma once
//---------------------------------------------------
// @file Animation.h -- a names sequence of frames played at a fixed rate
//
// Deliberately tiny: an animation knows its frame names, how long each frame
// lasts, and which frame is current. The owner decides *which* animation to
// play; the Animation only handles advancing through it
// ---------------------------------------------------
#include <string>
#include <vector>

namespace mario {
	class Animation {
		public:
			Animation() = default;
			void setFrames(std::vector<std::string>names, float frameDuration, bool loop = true);

			///Advance y "dt" seconds
			void update(float dt);

			///Restart form frame 0
			void reset();

			const std::string& currentFrame() const;

			///True once a non-looping animation has shown its last frame for its full
			/// duration. Used to know when a death animation has finished.
			bool finished() const {return finished_;}
			bool empty() const {return frames_.empty();}

		private:
			std::vector<std::string> frames_;
			float frameDuration_ = 0.1F;
			float elapsed_ = 0.0F;
			int current_ = 0;
			bool loop_ = true;
			bool finished_ = false;

			static const std::string kMissing;
	};
} // namespace mario
