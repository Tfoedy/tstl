# C++ development shell.
#
# Copied into a new project with:
#   nix flake init -t ~/.config/nixos-config#cpp
# and loaded automatically by direnv (.envrc: `use flake`) on `cd`.
#
{
  description = "C++ development shell";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs =
    { nixpkgs, ... }:
    let
      # Systems this shell is provided for. Add "aarch64-darwin" etc. if needed.
      systems = [
        "x86_64-linux"
        "aarch64-linux"
      ];

      # Builds { x86_64-linux = f pkgs; aarch64-linux = f pkgs; ... }
      forAllSystems = f: nixpkgs.lib.genAttrs systems (system: f nixpkgs.legacyPackages.${system});
    in
    {
      devShells = forAllSystems (pkgs: {
        # The compiler is chosen here, explicitly, through the stdenv:
        #   pkgs.gcc15Stdenv   -> GCC 15 (g++, plus make and coreutils)
        #   pkgs.clangStdenv   -> Clang instead of GCC
        # `mkShellNoCC` would give a shell without any compiler at all.
        default = pkgs.mkShell.override { stdenv = pkgs.gcc15Stdenv; } {
          packages = with pkgs; [
            # Build
            cmake
            ninja

            # Editor tooling: clangd (LSP), clang-format, clang-tidy.
            # Configured by compile_flags.txt / compile_commands.json,
            # .clang-format and .clang-tidy in the project root.
            clang-tools

            # Debugging
            gdb
            valgrind

            # Optional
            # ccache       # compilation cache
            # gtest        # GoogleTest
            # catch2_3     # Catch2 v3
            # fmt          # {fmt}
            # pkg-config   # needed when linking system libraries
          ];

          # Nix's compiler wrapper adds -D_FORTIFY_SOURCE, which warns on
          # every -O0 (debug) build. Not needed for local development.
          hardeningDisable = [ "fortify" ];

          # Environment variables read by CMake (3.15+ / 3.17+):
          # use Ninja by default and always write compile_commands.json
          # for clangd, without passing -G / -D flags by hand.
          CMAKE_GENERATOR = "Ninja";
          CMAKE_EXPORT_COMPILE_COMMANDS = "ON";
        };
      });
    };
}
