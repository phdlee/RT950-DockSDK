# decodesvc - the smallest FT8 app: the Dock's decode service does the audio, the slot clock, the decoding and the waterfall.
# Full 30 KB app RAM for the engine (main_LDS: data at the start of the window, the canvas keeps 16 rows).
PKG       := decodesvc
COMPS     := main
main_KIND := app
main_SRCS := main.c
main_LDS  := ../../sdk/link/app30k.ld
include ../../sdk/dock.mk
