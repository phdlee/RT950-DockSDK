# compat.mk - build an OLD CEC App Store app (cec_api_t, app.json) as a Dock package, unchanged sources.
# In the app's Makefile replace   include .../sdk/app.mk   by   include .../CECRT950ProBase/sdk/compat/compat.mk
#     APP := radio   SRCS := main.c   KIND := app | skin | audio | service   RAM_TOP := 1   ASSETS := assets.json
# -> build/<APP>.cpk (build/package.json is made from app.json by app2pkg.py: name, version, author, description, type,
#    role, flags -> perms, data_kb, assets, icon). Old "audio" and "service" apps become Dock "resident" packages.
SDKC      := $(dir $(lastword $(MAKEFILE_LIST)))
PKG       := $(APP)
COMPS     := c
c_KIND    := $(if $(filter skin,$(strip $(KIND))),skin,$(if $(filter audio service,$(strip $(KIND))),resident,app))
c_SRCS    := $(SRCS) $(SDKC)compat.c $(SDKC)compat_api.c
c_RAM_TOP := $(RAM_TOP)
c_EXTRA_CFLAGS := -I$(SDKC) -Wno-unused-function
PKG_JSON  := build/package.json
include $(SDKC)../dock.mk

$(PKG_JSON): app.json $(SDKC)app2pkg.py
	@$(PYTHON) -c "import os; os.makedirs('build', exist_ok=True)"
	$(PYTHON) -I $(SDKC)app2pkg.py app.json $(PKG_JSON) $(c_KIND)
