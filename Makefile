# SPDX-License-Identifier: GPL-3.0-only
# make SDK=/path/to/repriseos/rvx-sdk CROSS_COMPILE=arm-none-eabi-
main_SOURCES := main.c dim.c hw.c
include $(or $(SDK),$(error set SDK to the rvx-sdk folder from the revision in README.md))/rv.mk

# Host test of the schedule, fades, backlight steps and gamma tables.
.PHONY: check
check:
	@mkdir -p "$(OUT)"
	$(HOSTCC) -std=c11 -I"$(SDK)" -fsanitize=address,undefined -fno-sanitize=alignment \
	    -Wall -Wno-pointer-to-int-cast -Wno-int-to-pointer-cast test.c -o "$(OUT)/test"
	"$(OUT)/test"

HOSTCC ?= cc
