.DEFAULT_GOAL := all
include include/target.mk
include ros/versions.mk
include rules.mk

.PHONY: prereq
prereq:
	@bash scripts/check-prereq.sh $(filter test-qemu,$(MAKECMDGOALS))

include include/kernel.mk
include include/ros-packages.mk include/image.mk include/fit.mk

.PHONY: clean dirclean
clean:
	rm -rf $(foreach t,$(targets),"$(abspath $(BUILD_ROOT))/$(t)") "$(BIN_ROOT)/targets"
dirclean: clean
	rm -rf "$(DL_DIR)" "$(CURDIR)/staging_dir"
