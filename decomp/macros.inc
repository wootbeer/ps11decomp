; How the game's data is written in the assembly. docs/NOTES.md tells what each format is for.

; --- numbers
MACRO bigw ; words, the high byte first
	REPT _NARG
		db HIGH(\1), LOW(\1)
		SHIFT
	ENDR
ENDM

MACRO rgb ; colours: red, green, blue, 0 to 31
	REPT _NARG / 3
		dw (\1) | (\2) << 5 | (\3) << 10
		SHIFT 3
	ENDR
ENDM

MACRO far_pointer ; the bank as a word, the address
	dw BANK(\1), \1
ENDM

; --- objects. Speeds are in 1/256 of a pixel a frame.
MACRO object_type ; height, width, sprite, hits, score, routine, flags
	db \1, \2, \3, \4, \5
	dw \6
	db \7
ENDM

MACRO volley ; sound, frames to reload, frames between volleys while B is held, shots
	db \1, \2, \3, \4
ENDM

MACRO fire_pattern ; sound, shots
	db \1, \2
ENDM

MACRO shot ; height, width, Y and X from who fires, Y speed, X speed, sprite, hits, routine
	db \1
	bigw (\3) * 256, \5
	db \2
	bigw (\4) * 256, \6
	db \7, \8
	dw \9
ENDM

MACRO sprite_part ; Y, X, tile, attributes
	db \1, \2, \3, \4
ENDM

; --- the levels' scripts
MACRO script_line ; how many items follow
	db \1
ENDM
MACRO script_wait ; steps of the map until the next line
	db \1
ENDM
MACRO enemy ; type, Y, X, Y speed, X speed, its parameter, the item it leaves
	db \1 + 1, \2
	bigw \4
	db \3
	bigw \5
	db \6, \7
ENDM
MACRO script_end
	db $00
ENDM
MACRO event
	db $60 + \1
ENDM
MACRO play_song
	db $80 + \1
ENDM
MACRO mini_boss
	db $c0 + \1
ENDM
MACRO rows_left ; rows of the map still to come
	db $fe
	dw \1
ENDM
MACRO load_palette ; its number; its colours follow
	db $ff, \1
ENDM

; --- music: a pattern's commands. ch: the channel, 0 to 3.
MACRO pattern ; an entry of a song's order
	dw \1, BANK(\1)
ENDM
MACRO music_wait ; frames
	db $00, \1
ENDM
MACRO note ; note, instrument, ch
	db $01, \1, (\2) << 2 | (\3)
ENDM
MACRO instrument ; instrument, ch
	db $02, (\1) << 2 | (\2)
ENDM
MACRO music_volume ; volume, ch
	db $03, (\1) << 4 | (\2)
ENDM
MACRO vibrato ; steps, ch
	db $04, (\1) << 4 | (\2)
ENDM
MACRO no_slide ; ch
	db $05, \1
ENDM
MACRO priority
	db $06, \1
ENDM
MACRO next_pattern
	db $07
ENDM
MACRO jump_pattern ; bytes from the end of the order
	db $08
	dw \1
ENDM
MACRO tempo ; frames of a row
	db $0a, \1
ENDM
MACRO rows ; waits 1 to 4 rows
	db $0a + \1
ENDM
MACRO slide_up ; every so many frames, by this, ch
	db $0f, (\1) << 4 | ((\2) - 1) << 2 | (\3)
ENDM
MACRO slide_down
	db $10, (\1) << 4 | ((\2) - 1) << 2 | (\3)
ENDM
MACRO arpeggio ; the second and third notes above the first, ch
	db $11, (\1) << 4 | (\2), \3
ENDM
MACRO duty ; the register's value, ch
	db $12, (\1) | (\2)
ENDM

; --- sound effects and instruments: a channel's program
MACRO sfx_wait ; frames
	db $00, \1
ENDM
MACRO sfx_play ; at the music's note: what goes in the last register
	db $01, \1
ENDM
MACRO sfx_end
	db $02
ENDM
MACRO sfx_music_volume ; with the music's volume
	db $03, \1
ENDM
MACRO sfx_frequency
	db $04
	dw \1
ENDM
MACRO sfx_volume
	db $05, \1
ENDM
MACRO sfx_volume_frequency
	db $06, \1
	dw \2
ENDM
MACRO sfx_pan_both
	db $07
ENDM
MACRO sfx_pan_right
	db $08
ENDM
MACRO sfx_pan_left
	db $09
ENDM
MACRO sfx_tone ; the duty, or the noise
	db $0a, \1
ENDM
MACRO sfx_wave ; its number, 32 steps
	db $0a, \1
	bigw \2, \3, \4, \5, \6, \7, \8, \9
ENDM
MACRO sfx_sweep
	db $0b, \1
ENDM

; --- text, each in its screen's letters: charmap.inc
MACRO text ; the small letters of the briefings and the credits
	SETCHARMAP font
	db \#
ENDM
MACRO big_top ; the big letters, two tiles high
	SETCHARMAP font_top
	db \#
ENDM
MACRO big_bottom
	SETCHARMAP font_bottom
	db \#
ENDM
MACRO story_text
	SETCHARMAP story
	db \#
ENDM
MACRO menu_text
	SETCHARMAP menu
	db \#
ENDM
MACRO color_only_text
	SETCHARMAP color_only
	db \#
ENDM
