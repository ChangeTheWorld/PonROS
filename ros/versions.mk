ROS_VERSION ?= 7.25.3
ROS_ARCH ?= arm64
ROS_RELEASE := $(ROS_VERSION)-$(ROS_ARCH)
ROS_URL := https://github.com/elseif/MikroTikPatch/releases/download/$(ROS_RELEASE)
