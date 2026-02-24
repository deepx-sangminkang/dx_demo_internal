UBUNTU_VERSION?=20.04
DEMO_NAME:=dx-demo-$(UBUNTU_VERSION)
DEMO_VERSION:=$(shell cat release.ver)
ARCH?=x86_64
GH_OWNER?=deepx
GH_BRANCH?=main
GH_USER?=
GH_TOKEN?=
MODEL_PATH?=

.PHONY: all build_app_image container

# Check for Ubuntu Version
SUPPORTED_UBUNTU_VERSIONS := 18.04 20.04 22.04 24.04
ifneq ($(filter $(UBUNTU_VERSION),$(SUPPORTED_UBUNTU_VERSIONS)),)
else
$(error UBUNTU_VERSION $(UBUNTU_VERSION) is not supported. Supported version is 20.04 & 22.04)
endif

# Check for CPU Architecture
SUPPORTED_CPU_ARCH := x86_64 aarch64 
ifneq ($(filter $(ARCH),$(SUPPORTED_CPU_ARCH)),)
else
$(error ARCH $(ARCH) is not supported. Supported CPU is x86_64 & aarch64)
endif

# Check for Github Owner
SUPPORTED_GH_OWNER := DEEPX-AI deepx
ifneq ($(filter $(GH_OWNER),$(SUPPORTED_GH_OWNER)),)
else
$(error GH_OWNER $(GH_OWNER) is not supported. Supported github owner is DEEPX-AI)
endif

# Run TC Scripts
run_tc:
	@echo "Run TC Scrips (1, 4, 6, 8, 9, 10, 11)"
	@./setup.sh --force-remove-models
	@for tcs in 01 04 06 08 09 10 11;do echo && echo start tc : tc_$$tcs.py && python ./test/tc_scripts/tc_$$tcs.py || exit 1; done

# Run TC Scripts for Sonarqube analysis
run_tc_sonar:
	@echo "Run TC Scripts with coverage (1, 4, 6, 8, 9, 10, 11)"
	@./setup.sh --docker_volume_path="../workspace"
	@coverage erase
	@for tcs in 01 04 06 08 09 10 11; do \
			echo && echo start tc : tc_$$tcs.py && \
			coverage run -a ./test/tc_scripts/tc_$$tcs.py || exit 1; \
	done
	@coverage xml -o coverage.xml
	@coverage report