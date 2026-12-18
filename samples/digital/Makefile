# digital - FT8 / FT4 / WSPR screens for the Dock (one app component, three menu entries)
# The QSO sequencer (ft_qso.c) is compiled into the app.
PKG       := digital
COMPS     := main
main_KIND := app
main_SRCS := main.c shim.c ft_qso.c
main_EXTRA_CFLAGS := -I.
include ../../sdk/dock.mk
