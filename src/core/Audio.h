///---------------------------------------
/// @file Audio.h --- sound and music, on top of the SDL2_mixer.
/// The mixer is treated as strictly optional. machines wit no sound card, Ci
///boxes and headless --shot runs all have to keep working, so every method
///here is safe to call when init() failed the game just stays silent .That
///is why nothing returns a fatal error.
//
///The WAV files are geenrated by tools/make_sfx.py -- thee no
//third-oary audio assets in the project
//----------------------------------------

#include <SDL2/SDL_mixer.h>
#include <string>
#include "./core/Sfx.h"

namespace mario{
	class Audio{
		private:
			void applyVolume();

			///One entry per Sfx, indexed by the enum
			Mix_Chunk* chunks_[static_cast<std::size_t>(Sfx::Count)]{};
			Mix_Music* music_ = nullptr;

			bool available_ = false;
			bool subsystemOwned_{false};
			bool muted_{false};
			float volume_{0.75F};
			int playCount_{0};


			//Where the WAVs were found, so music can be loaded lazily by name.
			std::string directory_;
		public:

		    Audio() = default;
			~Audio();

			Audio(const Audio&) = delete;
			Audio& operator=(const Audio&) = delete;

			//Open the audio device and load every sound, REturns false if audio is
			//unavailable, in which case the game runs silently, `error` is filled in
			//for the log, but a failure here is never fatal.
			bool init(std::string& error);

			void shutdown();

			///True when the mixer opened and the effects loaded
			bool available() const {return available_;}
			void play(Sfx sfx);

			///start the looping background track. Does nothing if audio is off
			void playMusic(const std::string& name);

			void stopMusic();

			bool muted() const {return muted_;}
			void setMuted(bool muted);

			///How many effects have actually reached the mixer, and how many are
			///sounding right now, Printed by --fps-log, which is how you tell a
			///broken sound path from a quiet one
			int playCount() const {return playCount_;}
			int playingChannels() const;


			///Global effects volume, 0..1. Applied per channel as sounds start.
			void setVolume(float volume);

	};

}
