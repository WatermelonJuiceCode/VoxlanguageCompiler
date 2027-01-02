/-
## Audio (module)
Audio playback (Music and Sound) system for Vox Window.
Play background music, or fire short sound effects at the right moment.

Vox Window 的声音模块：Music 负责背景音乐，Sound 负责短音效，
几行调用就能让画面热闹起来 🎵
-/
using Code;
using voxWindowFor;

extern {
	int64 vox_music_load(string path);
	void  vox_music_play(int64 handle, bool loop);
	void  vox_music_pause(int64 handle);
	void  vox_music_resume(int64 handle);
	void  vox_music_stop(int64 handle);
	void  vox_music_set_volume(int64 handle, int volume);
	void  vox_music_destroy(int64 handle);
	double vox_music_get_duration(int64 handle);
	int64  vox_music_get_frame_count(int64 handle);
	int    vox_music_get_sample_rate(int64 handle);
	int    vox_music_get_channels(int64 handle);
	int    vox_music_get_volume(int64 handle);
	bool   vox_music_is_playing(int64 handle);
	bool   vox_music_is_paused(int64 handle);
	List<float> vox_music_get_samples(int64 handle);

	int64 vox_sound_load(string path);
	void  vox_sound_play(int64 handle);
	void  vox_sound_stop(int64 handle);
	void  vox_sound_destroy(int64 handle);
	double vox_sound_get_duration(int64 handle);
	int64  vox_sound_get_frame_count(int64 handle);
	int    vox_sound_get_sample_rate(int64 handle);
	int    vox_sound_get_channels(int64 handle);
	int    vox_sound_get_volume(int64 handle);
	bool   vox_sound_is_playing(int64 handle);
	List<float> vox_sound_get_samples(int64 handle);
	void   vox_sound_set_volume(int64 handle, int volume);
}

/-
One background-music track you can play, pause, resume, stop and change the volume of.
Create it from a File (a path that cannot be loaded raises FileNotFoundException),
then keep the object around to steer the playback.

一首可以播放、暂停、继续、停止和调音量的背景音乐。
用一个 File 创建它（文件加载失败会抛 FileNotFoundException），
之后留着这个对象，就能继续控制它 😊
-/
class Music {
	private int64 handle;

	public void _init_() {
		self.handle = 0;
	}

	public void _init_(File file) {
		self.handle = vox_music_load(file.path());
		if (self.handle == 0) {
			raise FileNotFoundException("Cannot load audio: " + file.path());
		}
	}

	/- Returns the raw audio handle used by the runtime bridge. -/
	public int64 getHandle() { return self.handle; }

	/- Returns the track duration in seconds. -/
	public double getDuration() { return vox_music_get_duration(self.handle); }

	/- Returns the number of decoded PCM frames. -/
	public int64 getFrameCount() { return vox_music_get_frame_count(self.handle); }

	/- Returns the decoded PCM sample rate. -/
	public int getSampleRate() { return vox_music_get_sample_rate(self.handle); }

	/- Returns the channel count (stereo = 2). -/
	public int getChannels() { return vox_music_get_channels(self.handle); }

	/- Returns the current volume as an integer from 0 to 100. -/
	public int getVolume() { return vox_music_get_volume(self.handle); }

	/- Returns true while playback is active and not paused. -/
	public bool isPlaying() { return vox_music_is_playing(self.handle); }

	/- Returns true while playback is paused. -/
	public bool isPaused() { return vox_music_is_paused(self.handle); }

	/- Returns a snapshot of all decoded interleaved stereo float samples. -/
	public List<float> getRawSamples() { return vox_music_get_samples(self.handle); }

	/-
	Start this track, repeating forever if you ask for it.
	Args:
	 - loop (bool): true keeps the track repeating until you stop it; defaults to false.

	开始播放这首音乐；需要的话可以让它一直循环。
	参数：
	 - loop (bool)：为 true 时会一直循环，直到你把它停掉；默认 false。
	-/
	public void play(bool loop=false) {
		if (self.handle != 0) vox_music_play(self.handle, loop);
	}

	/-
	Pause the music right where it is, so resume() can pick it up again.

	把音乐暂停在当前位置，之后可以用 resume() 接着播。
	-/
	public void pause() {
		if (self.handle != 0) vox_music_pause(self.handle);
	}

	/-
	Carry on playing after a pause().

	暂停之后继续播放。
	-/
	public void resume() {
		if (self.handle != 0) vox_music_resume(self.handle);
	}

	/-
	Stop the music completely; call play() when you want it back.

	把音乐彻底停掉；想再听到它就再调用一次 play()。
	-/
	public void stop() {
		if (self.handle != 0) vox_music_stop(self.handle);
	}

	/-
	Make this music louder or quieter.
	Args:
	 - volume (int): the new volume level to apply.

	调大或调小这首音乐的音量。
	参数：
	 - volume (int)：要设置的新音量。
	-/
	public void setVolume(int volume) {
		if (self.handle != 0) vox_music_set_volume(self.handle, volume);
	}

	/-
	Free the music and its memory; later calls on this object quietly do nothing.

	释放这首音乐占用的资源；之后再在这个对象上调用方法都不会有反应。
	-/
	public void destroy() {
		if (self.handle != 0) {
			vox_music_destroy(self.handle);
			self.handle = 0;
		}
	}
}

/-
A short sound effect: load it once, then play() it whenever something happens.
Create it from a File; a path that cannot be loaded raises FileNotFoundException.

一段短音效：加载一次，之后有事情发生就 play() 一下。
用一个 File 创建它；文件加载失败会抛 FileNotFoundException 🎵
-/
class Sound {
	private int64 handle;

	public void _init_() {
		self.handle = 0;
	}

	public void _init_(File file) {
		self.handle = vox_sound_load(file.path());
		if (self.handle == 0) {
			raise FileNotFoundException("Cannot load sound: " + file.path());
		}
	}

	/- Returns the raw audio handle used by the runtime bridge. -/
	public int64 getHandle() { return self.handle; }

	/- Returns the sound duration in seconds. -/
	public double getDuration() { return vox_sound_get_duration(self.handle); }

	/- Returns the number of decoded PCM frames. -/
	public int64 getFrameCount() { return vox_sound_get_frame_count(self.handle); }

	/- Returns the decoded PCM sample rate. -/
	public int getSampleRate() { return vox_sound_get_sample_rate(self.handle); }

	/- Returns the channel count (stereo = 2). -/
	public int getChannels() { return vox_sound_get_channels(self.handle); }

	/- Returns the current volume as an integer from 0 to 100. -/
	public int getVolume() { return vox_sound_get_volume(self.handle); }

	/- Sets the sound volume (0 to 100). -/
	public void setVolume(int volume) { vox_sound_set_volume(self.handle, volume); }

	/- Returns true while the sound is active. -/
	public bool isPlaying() { return vox_sound_is_playing(self.handle); }

	/- Returns a snapshot of all decoded interleaved stereo float samples. -/
	public List<float> getRawSamples() { return vox_sound_get_samples(self.handle); }

	/-
	Play this sound effect.
	Args:
	 - loop (bool): kept to match Music.play(); a sound effect currently plays once either way.

	播放这段音效。
	参数：
	 - loop (bool)：为了和 Music.play() 保持一致而保留；目前音效都只播一遍。
	-/
	public void play(bool loop=false) {
		if (self.handle != 0) vox_sound_play(self.handle);
	}

	/-
	Stop the sound effect if it is still sounding.

	如果这段音效还在响，就把它停掉。
	-/
	public void stop() {
		if (self.handle != 0) vox_sound_stop(self.handle);
	}

	/-
	Free the sound effect's resources once you are done with it.

	不再需要这段音效时，释放它占用的资源。
	-/
	public void destroy() {
		if (self.handle != 0) {
			vox_sound_destroy(self.handle);
			self.handle = 0;
		}
	}
}
