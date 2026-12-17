# C++ development shell (GCC 16 + clang-based tooling for clangd / clang-format / clang-tidy).
#
#   nix flake init -t ~/.config/nixos-config#cppdev
{
    description = "C++ development shell";

    inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

    outputs =
        { nixpkgs, ... }:
        let
            systems = [
                "x86_64-linux"
                "aarch64-linux"
            ];
            forAllSystems = f: nixpkgs.lib.genAttrs systems (system: f nixpkgs.legacyPackages.${system});
        in
        {
            devShells = forAllSystems (
                pkgs:
                let
                    stdenv = pkgs.gcc16Stdenv;
                    gcc = stdenv.cc;
                    llvm = pkgs.llvmPackages_23;
                in
                {
                    default = pkgs.mkShell.override { inherit stdenv; } {
                        packages = [
                            # Build
                            pkgs.cmake
                            pkgs.ninja
                            pkgs.ccache
                            pkgs.mold # opt-in per project: -DCMAKE_LINKER_TYPE=MOLD

                            # Editor and static analysis
                            llvm.clang-tools
                            pkgs.include-what-you-use

                            # llvm-symbolizer, llvm-mca, llvm-objdump, llvm-cxxfilt
                            llvm.llvm

                            # Debugging
                            pkgs.gdb
                            pkgs.valgrind
                            pkgs.strace

                            # Profiling
                            pkgs.hotspot
                            pkgs.heaptrack
                            pkgs.hyperfine
                            pkgs.bloaty

                            # Coverage
                            pkgs.gcovr
                        ];

                        hardeningDisable = [ "all" ];
                        NIX_ENFORCE_NO_NATIVE = false;

                        CMAKE_GENERATOR = "Ninja";
                        CMAKE_EXPORT_COMPILE_COMMANDS = "ON";
                        CMAKE_C_COMPILER_LAUNCHER = "ccache";
                        CMAKE_CXX_COMPILER_LAUNCHER = "ccache";

                        CLANGD_FLAGS = "--query-driver=${gcc}/bin/*";

                        ASAN_SYMBOLIZER_PATH = "${llvm.llvm}/bin/llvm-symbolizer";
                        ASAN_OPTIONS = "detect_leaks=1:detect_stack_use_after_return=1:check_initialization_order=1:strict_init_order=1";
                        UBSAN_OPTIONS = "print_stacktrace=1";
                    };
                }
            );
        };
}
