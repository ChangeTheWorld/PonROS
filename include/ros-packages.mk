MAIN_NPK := $(DL_DIR)/routeros-$(ROS_RELEASE).npk
EXTRA_NPKS := $(foreach pkg,$(ROS_EXTRA_PACKAGES),$(DL_DIR)/$(pkg)-$(ROS_RELEASE).npk)
MANIFEST := ros/sha256sums/$(ROS_RELEASE).sha256

.PHONY: packages
packages: prereq
	mkdir -p "$(DL_DIR)"
	@for file in $(notdir $(MAIN_NPK) $(EXTRA_NPKS)); do \
		hash=$$(awk -v name="$$file" '$$2 == name {print $$1}' "$(MANIFEST)"); \
		[[ $$hash =~ ^[0-9a-f]{64}$$ ]] || { echo "Missing checksum for $$file"; exit 1; }; \
		dest="$(DL_DIR)/$$file"; \
		if [[ -f "$$dest" ]]; then \
			echo "$$hash  $$dest" | sha256sum -c -; \
			continue; \
		fi; \
		tmp=$$(mktemp "$(DL_DIR)/.npk.XXXXXX"); \
		trap 'rm -f "$$tmp"' EXIT; \
		if [[ -n "$(ROS_NPK_DIR)" && -f "$(ROS_NPK_DIR)/$$file" ]]; then \
			cp "$(ROS_NPK_DIR)/$$file" "$$tmp"; \
		else \
			curl -fL --retry 3 "$(ROS_URL)/$$file" -o "$$tmp"; \
		fi; \
		echo "$$hash  $$tmp" | sha256sum -c -; \
		mv "$$tmp" "$$dest"; \
	done
