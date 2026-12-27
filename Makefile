CC      ?= cc
CXX     ?= c++
AR      ?= ar
PREFIX  ?= /usr/local
CFLAGS  ?= -O2 -g
CXXFLAGS ?= -O2 -g
WARN    := -std=c11 -Wall -Wextra -Werror -fno-strict-aliasing -D_DEFAULT_SOURCE
MU_NEW  := third_party/mugfx/desktop
HB_CFLAGS := $(shell pkg-config --cflags harfbuzz 2>/dev/null || echo -I/usr/include/harfbuzz)
HB_LIBS   := $(shell pkg-config --libs harfbuzz 2>/dev/null || echo -lharfbuzz)
INCLUDE := -I$(MU_NEW)/external/vulkan/include -I$(MU_NEW) -I. $(HB_CFLAGS)
LIBS    := -lm -ldl -lpthread $(HB_LIBS)
DEPEND  := -MMD -MP
BIN_DIR := build/bin
TEST_DIR := build/tests

GLFW_SRC := context init input monitor platform vulkan window egl_context osmesa_context \
            null_init null_monitor null_window null_joystick \
            posix_module posix_time posix_thread posix_poll linux_joystick

ifeq ($(WAYLAND),1)
WINDOW_SYSTEM  := wayland
GLFW_SRC       += wl_init wl_monitor wl_window
GLFW_FLAGS     := -D_GLFW_WAYLAND -DHAVE_MEMFD_CREATE -Ibuild/wayland
PLATFORM_FLAGS := -DPLATFORM_NO_LIBDECOR
else
WINDOW_SYSTEM  := x11
GLFW_SRC       += x11_init x11_monitor x11_window xkb_unicode glx_context
GLFW_FLAGS     := -D_GLFW_X11
PLATFORM_FLAGS :=
endif

GLFW_OBJ := $(GLFW_SRC:%=build/glfw/%.o)
LIB_OBJ  := build/anim.o build/anim_svg.o build/anim_pcs.o build/anim_extra.o build/anim_render.o build/anim_script.o build/anim_features.o build/vk.o build/mu.o

all: libmu_anim.a mu_anim anim_dsl

lib: libmu_anim.a

libmu_anim.a: $(LIB_OBJ) build/platform.o $(GLFW_OBJ)
	$(AR) rcs $@ $^

mu_anim: $(BIN_DIR)/mu_anim

$(BIN_DIR)/mu_anim: build/main.o libmu_anim.a | $(BIN_DIR)
	$(CC) $^ -o $@ $(LIBS)

test_anim: $(TEST_DIR)/test_anim

$(TEST_DIR)/test_anim: build/test_anim.o build/platform.o $(LIB_OBJ) $(GLFW_OBJ) | $(TEST_DIR)
	$(CC) $^ -o $@ $(LIBS)

test_semantic_math: $(TEST_DIR)/test_semantic_math

$(TEST_DIR)/test_semantic_math: build/test_semantic_math.o build/platform.o $(LIB_OBJ) $(GLFW_OBJ) | $(TEST_DIR)
	$(CC) $^ -o $@ $(LIBS)

check-math: test_semantic_math
	./$(TEST_DIR)/test_semantic_math

test_dsl_authoring: $(TEST_DIR)/test_dsl_authoring

$(TEST_DIR)/test_dsl_authoring: build/test_dsl_authoring.o build/platform.o $(LIB_OBJ) $(GLFW_OBJ) | $(TEST_DIR)
	$(CC) $^ -o $@ $(LIBS)

check-authoring: test_dsl_authoring
	./$(TEST_DIR)/test_dsl_authoring

test_layout_api: $(TEST_DIR)/test_layout_api

$(TEST_DIR)/test_layout_api: build/test_layout_api.o build/platform.o $(LIB_OBJ) $(GLFW_OBJ) | $(TEST_DIR)
	$(CC) $^ -o $@ $(LIBS)

check-layout: test_layout_api
	./$(TEST_DIR)/test_layout_api

test_all_features: $(TEST_DIR)/test_all_features

$(TEST_DIR)/test_all_features: build/test_all_features.o build/platform.o $(LIB_OBJ) $(GLFW_OBJ) | $(TEST_DIR)
	$(CC) $^ -o $@ $(LIBS)

check-features: test_all_features
	./$(TEST_DIR)/test_all_features

bench_reactive: $(TEST_DIR)/bench_reactive

$(TEST_DIR)/bench_reactive: build/bench_reactive.o build/platform.o $(LIB_OBJ) $(GLFW_OBJ) | $(TEST_DIR)
	$(CC) $^ -o $@ $(LIBS)

bench-reactive: bench_reactive
	./$(TEST_DIR)/bench_reactive

bench_snapshot: $(TEST_DIR)/bench_snapshot

$(TEST_DIR)/bench_snapshot: build/bench_snapshot.o build/platform.o $(LIB_OBJ) $(GLFW_OBJ) | $(TEST_DIR)
	$(CC) $^ -o $@ $(LIBS)

physics_cs_demo: $(BIN_DIR)/physics_cs_demo

$(BIN_DIR)/physics_cs_demo: build/physics_cs_showcase.o build/platform.o $(LIB_OBJ) $(GLFW_OBJ) | $(BIN_DIR)
	$(CC) $^ -o $@ $(LIBS)

graphics_pipeline_demo: $(BIN_DIR)/graphics_pipeline_demo

$(BIN_DIR)/graphics_pipeline_demo: build/graphics_pipeline_explainer.o build/platform.o $(LIB_OBJ) $(GLFW_OBJ) | $(BIN_DIR)
	$(CC) $^ -o $@ $(LIBS)

uniform_circular_motion_demo: $(BIN_DIR)/uniform_circular_motion_demo

$(BIN_DIR)/uniform_circular_motion_demo: build/uniform_circular_motion.o build/platform.o $(LIB_OBJ) $(GLFW_OBJ) | $(BIN_DIR)
	$(CC) $^ -o $@ $(LIBS)

quaternions_demo: $(BIN_DIR)/quaternions_demo

$(BIN_DIR)/quaternions_demo: build/quaternions_viz.o build/platform.o $(LIB_OBJ) $(GLFW_OBJ) | $(BIN_DIR)
	$(CC) $^ -o $@ $(LIBS)

noise_viz_demo: $(BIN_DIR)/noise_viz_demo

$(BIN_DIR)/noise_viz_demo: build/noise_algorithms_viz.o build/platform.o $(LIB_OBJ) $(GLFW_OBJ) | $(BIN_DIR)
	$(CC) $^ -o $@ $(LIBS)

threed_demo: $(BIN_DIR)/threed_demo

$(BIN_DIR)/threed_demo: build/threed_transitions_showcase.o build/platform.o $(LIB_OBJ) $(GLFW_OBJ) | $(BIN_DIR)
	$(CC) $^ -o $@ $(LIBS)

anim_dsl: $(BIN_DIR)/anim_dsl

$(BIN_DIR)/anim_dsl: build/anim_dsl_cli.o build/platform.o $(LIB_OBJ) $(GLFW_OBJ) | $(BIN_DIR)
	$(CC) $^ -o $@ $(LIBS)

anim_dsl_hot: $(BIN_DIR)/anim_dsl_hot

$(BIN_DIR)/anim_dsl_hot: build/anim_dsl_hot.o build/hot_common.o build/hot_watcher.o build/platform.o $(LIB_OBJ) $(GLFW_OBJ) | $(BIN_DIR)
	$(CC) $^ -o $@ $(LIBS)

anim_dsl_watch_cli: $(BIN_DIR)/anim_dsl_watch

$(BIN_DIR)/anim_dsl_watch: build/anim_dsl_watch.o build/hot_common.o build/hot_watcher.o build/platform.o $(LIB_OBJ) $(GLFW_OBJ) | $(BIN_DIR)
	$(CC) $^ -o $@ $(LIBS)

anim_dsl_daemon: $(BIN_DIR)/anim_dsl_daemon

$(BIN_DIR)/anim_dsl_daemon: build/anim_dsl_daemon.o build/hot_common.o build/hot_watcher.o build/platform.o $(LIB_OBJ) $(GLFW_OBJ) | $(BIN_DIR)
	$(CC) $^ -o $@ $(LIBS) -lpthread

examples: physics_cs_demo graphics_pipeline_demo uniform_circular_motion_demo quaternions_demo noise_viz_demo threed_demo cpp_quickstart primes_spiral anim_dsl anim_dsl_hot anim_dsl_watch_cli anim_dsl_daemon

cpp_quickstart: $(BIN_DIR)/cpp_quickstart

$(BIN_DIR)/cpp_quickstart: build/quickstart_cpp.o libmu_anim.a | $(BIN_DIR)
	$(CXX) $^ -o $@ $(LIBS)

build/quickstart_cpp.o: examples/quickstart.cpp anim.hpp anim.h Makefile | build
	$(CXX) $(CXXFLAGS) -std=c++11 -Wall -Wextra -Werror $(INCLUDE) $(DEPEND) -c $< -o $@

primes_spiral: $(BIN_DIR)/primes_spiral

$(BIN_DIR)/primes_spiral: build/primes_spiral_cpp.o libmu_anim.a | $(BIN_DIR)
	$(CXX) $^ -o $@ $(LIBS)

build/primes_spiral_cpp.o: examples/primes_spiral.cpp anim.hpp anim.h Makefile | build
	$(CXX) $(CXXFLAGS) -std=c++11 -Wall -Wextra -Werror $(INCLUDE) $(DEPEND) -c $< -o $@

run-cpp: libmu_anim.a | $(BIN_DIR)
	@test -n "$(FILE)" || { echo "Usage: make run-cpp FILE=scene.cpp" >&2; exit 2; }
	@test -f "$(FILE)" || { echo "C++ source not found: $(FILE)" >&2; exit 2; }
	$(CXX) $(CXXFLAGS) -std=c++11 -Wall -Wextra -Werror $(INCLUDE) "$(FILE)" libmu_anim.a -o "$(BIN_DIR)/$(notdir $(basename $(FILE)))" $(LIBS)
	./$(BIN_DIR)/$(notdir $(basename $(FILE)))

build/main.o: main.c Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/physics_cs_showcase.o: examples/physics_cs_showcase.c Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/graphics_pipeline_explainer.o: examples/graphics_pipeline_explainer.c Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/uniform_circular_motion.o: examples/uniform_circular_motion.c Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/quaternions_viz.o: examples/quaternions_viz.c Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/noise_algorithms_viz.o: examples/noise_algorithms_viz.c Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/threed_transitions_showcase.o: examples/threed_transitions_showcase.c Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/anim_dsl_cli.o: examples/anim_dsl_cli.c Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/anim_dsl_hot.o: examples/anim_dsl_hot.c Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/anim_dsl_watch.o: examples/anim_dsl_watch.c Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/anim_dsl_daemon.o: anim_dsl_daemon.c Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/hot_common.o: examples/hot_common.c Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/hot_watcher.o: examples/hot_watcher.c examples/hot_common.h Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/test_semantic_math.o: tests/test_semantic_math.c anim.h anim_script.h Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/test_dsl_authoring.o: tests/test_dsl_authoring.c anim.h anim_internal.h anim_script.h Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/test_layout_api.o: tests/test_layout_api.c anim.h anim_script.h Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/test_all_features.o: tests/test_all_features.c anim.h anim_script.h Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/test_anim.o: tests/test_anim.c anim.h anim_script.h Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/bench_reactive.o: tests/bench_reactive.c anim.h anim_script.h Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/bench_snapshot.o: tests/bench_snapshot.c anim.h anim_internal.h Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/anim.o: anim.c anim.h anim_internal.h Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/anim_svg.o: anim_svg.c anim.h anim_internal.h Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/anim_pcs.o: anim_pcs.c anim.h anim_internal.h Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/anim_extra.o: anim_extra.c anim.h anim_internal.h Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/anim_render.o: anim_render.c anim.h anim_internal.h Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) -DMU_ANIM_SHADER_DIR=\"$(PREFIX)/share/mu_anim/shaders\" $(DEPEND) -c $< -o $@

build/anim_script.o: anim_script.c anim_script.h anim.h anim_internal.h Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/anim_features.o: anim_features.c anim.h anim_internal.h Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/vk.o: $(MU_NEW)/vk.c Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(DEPEND) -c $< -o $@

build/platform.o: $(MU_NEW)/platform.c Makefile build/window-system
	$(CC) $(CFLAGS) $(WARN) $(INCLUDE) $(PLATFORM_FLAGS) $(DEPEND) -c $< -o $@

build/mu.o: $(MU_NEW)/external/mu_lib/mu.c Makefile | build
	$(CC) $(CFLAGS) $(WARN) $(DEPEND) -c $< -o $@

build/glfw/%.o: $(MU_NEW)/external/glfw/src/%.c Makefile build/window-system | build/glfw
	$(CC) $(CFLAGS) -std=c99 -w $(GLFW_FLAGS) -D_DEFAULT_SOURCE -I$(MU_NEW)/external/glfw/include $(DEPEND) -c $< -o $@

build/window-system: FORCE | build
	@echo $(WINDOW_SYSTEM) | cmp -s - $@ || echo $(WINDOW_SYSTEM) > $@

build build/glfw build/wayland build/bin build/tests:
	mkdir -p $@

# Requires an X11/Wayland display and Vulkan; on headless Linux use
# xvfb-run -a make check-hot (with a software Vulkan ICD if needed).
check-hot: anim_dsl_hot anim_dsl_daemon
	python3 tests/test_hot_reload.py

check: test_anim test_dsl_authoring test_semantic_math test_layout_api test_all_features
	./$(TEST_DIR)/test_anim
	./$(TEST_DIR)/test_dsl_authoring
	./$(TEST_DIR)/test_semantic_math
	./$(TEST_DIR)/test_layout_api
	./$(TEST_DIR)/test_all_features

check-san:
	$(MAKE) -B CFLAGS="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer" \
		LIBS="$(LIBS) -fsanitize=address,undefined" check

bench: bench_snapshot
	./$(TEST_DIR)/bench_snapshot

# Frame-level reveal verification (needs a GPU renderer; not part of `make test`).
verify-reveals: anim_dsl
	tools/verify_reveals.py --cli $(BIN_DIR)/anim_dsl examples/reveal_gallery.anim --rows 6 --cols 3 \
		--row-duration 2.2 --scan-row 0 --scan-fps 30

shot: mu_anim
	./$(BIN_DIR)/mu_anim --shot demo_shot.png --validate 1

video: mu_anim
	./$(BIN_DIR)/mu_anim --video demo.mp4

clean:
	rm -rf build libmu_anim.a mu_anim.pc mu_anim test_anim test_dsl_authoring test_semantic_math bench_snapshot bench_reactive physics_cs_demo graphics_pipeline_demo uniform_circular_motion_demo quaternions_demo noise_viz_demo threed_demo cpp_quickstart primes_spiral anim_dsl

mu_anim.pc: Makefile
	@printf 'prefix=%s\nexec_prefix=$${prefix}\nlibdir=$${prefix}/lib\nincludedir=$${prefix}/include\n\nName: mu_anim\nDescription: C11 + Vulkan + Slang mathematical & technical animation engine and .anim DSL\nVersion: 1.0.0\nLibs: -L$${libdir} -lmu_anim %s\nCflags: -I$${includedir}/mu_anim\n' "$(PREFIX)" "$(LIBS)" > $@

install: libmu_anim.a anim_dsl anim_dsl_hot anim_dsl_watch_cli anim_dsl_daemon mu_anim.pc
	install -d "$(DESTDIR)$(PREFIX)/lib/pkgconfig" "$(DESTDIR)$(PREFIX)/include/mu_anim" "$(DESTDIR)$(PREFIX)/bin" "$(DESTDIR)$(PREFIX)/share/mu_anim/shaders"
	install -m 644 libmu_anim.a "$(DESTDIR)$(PREFIX)/lib/libmu_anim.a"
	install -m 644 anim.h anim.hpp anim_script.h "$(DESTDIR)$(PREFIX)/include/mu_anim/"
	install -m 644 mu_anim.pc "$(DESTDIR)$(PREFIX)/lib/pkgconfig/mu_anim.pc"
	install -m 755 "$(BIN_DIR)/anim_dsl" "$(DESTDIR)$(PREFIX)/bin/anim_dsl"
	install -m 755 "$(BIN_DIR)/anim_dsl_hot" "$(DESTDIR)$(PREFIX)/bin/anim_dsl_hot"
	install -m 755 "$(BIN_DIR)/anim_dsl_watch" "$(DESTDIR)$(PREFIX)/bin/anim_dsl_watch"
	install -m 755 "$(BIN_DIR)/anim_dsl_daemon" "$(DESTDIR)$(PREFIX)/bin/anim_dsl_daemon"
	install -m 644 shaders/anim.*.spv "$(DESTDIR)$(PREFIX)/share/mu_anim/shaders/"

uninstall:
	rm -rf "$(DESTDIR)$(PREFIX)/include/mu_anim" "$(DESTDIR)$(PREFIX)/share/mu_anim" \
	       "$(DESTDIR)$(PREFIX)/lib/libmu_anim.a" "$(DESTDIR)$(PREFIX)/lib/pkgconfig/mu_anim.pc" \
	       "$(DESTDIR)$(PREFIX)/bin/anim_dsl" "$(DESTDIR)$(PREFIX)/bin/anim_dsl_hot" \
	       "$(DESTDIR)$(PREFIX)/bin/anim_dsl_watch" "$(DESTDIR)$(PREFIX)/bin/anim_dsl_daemon"

shaders:
	for ep in vs_screen fs_bg vs_surface3d fs_surface3d vs_band fs_band fs_band_depth fs_accum_blit fs_bloom_prefilter fs_bloom_down fs_bloom_up fs_composite; do \
		stage=fragment; \
		case $$ep in vs_*) stage=vertex;; esac; \
		slangc shaders/anim.slang -target spirv -fvk-use-entrypoint-name -entry $$ep -stage $$stage -o shaders/anim.$$ep.spv; \
	done

FORCE:

-include $(wildcard build/*.d build/glfw/*.d)

.PHONY: all lib examples mu_anim anim_dsl anim_dsl_hot anim_dsl_watch_cli anim_dsl_daemon run-cpp \
	physics_cs_demo graphics_pipeline_demo uniform_circular_motion_demo quaternions_demo noise_viz_demo threed_demo \
	cpp_quickstart primes_spiral test_anim test_dsl_authoring test_semantic_math test_layout_api test_all_features bench_reactive bench_snapshot \
	check check-authoring check-hot check-math check-layout check-features check-san bench bench-reactive shot video install uninstall clean shaders FORCE
