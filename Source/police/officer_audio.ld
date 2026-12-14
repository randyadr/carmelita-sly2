/* Original1470 private runtime; old four-argument (including this) FOpen. */
ob_pcm_open = 0x94e50;
ob_pcm_destroy = 0x7c9170;
ob_pcm_push = 0x95130;
ob_pcm_queued = 0x954e0;
ob_pcm_start = 0x95560;
ob_pcm_levels = 0x955c0;
ob_pcm_pitch = 0x95ad0;
ob_fseek64 = 0x7c2d80;
ob_ftell64 = 0x7c2d50;
ob_sound_attenuate = 0x649b90;
ob_sound_levels = 0x6282a0;
ob_sound_paused = 0x628510;
/* The old native 989snd bank/voice APIs; no Sly3 object layout is written. */
ob_disc_read = 0x193580;
ob_snd_bank_load = 0x62b410;
ob_snd_bank_id = 0x627260;
ob_snd_bank_count = 0x6271c0;
ob_snd_bank_unload = 0x629930;
ob_snd_play = 0x631590;
ob_snd_playing = 0x626eb0;
ob_snd_stop = 0x631cc0;
ob_snd_params = 0x626f60;
ob_audio_hooks = 0x14bee60;
