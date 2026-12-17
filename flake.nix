{
  description = "pid • desktop office for coding agents";
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/1766437c5509f444c1b15331e82b8b6a9b967000";
  outputs = { self, nixpkgs }:
    let
      system = "x86_64-linux";
      pkgs = import nixpkgs { inherit system; };
      dev = with pkgs; [ cmake ninja pkg-config SDL2 cargo rustc rustfmt python312
        curl unzip zip git libpng clang-tools xdotool xorg.xorgserver ];
      lvgl = pkgs.fetchurl {
        url = "https://codeload.github.com/lvgl/lvgl/tar.gz/refs/tags/v8.4.0";
        hash = "sha256-O0VNYC4WZ7m9LENPXoFWdT2Szz5x/ECgyw2Z/KmmBb4=";
      };
    in {
      packages.${system}.default = pkgs.stdenv.mkDerivation {
        pname = "pid-sim";
        version = "0.1.0";
        src = self;
        nativeBuildInputs = with pkgs; [ cmake ninja pkg-config ];
        buildInputs = with pkgs; [ SDL2 libpng ];
        postUnpack = ''
          mkdir -p "$sourceRoot/.deps"
          tar -xzf ${lvgl} -C "$sourceRoot/.deps" lvgl-8.4.0/{src,lvgl.h}
        '';
        doCheck = true;
        installPhase = "install -Dm755 pid-sim $out/bin/pid-sim";
        meta.mainProgram = "pid-sim";
      };
      devShells.${system} = {
        default = pkgs.mkShell { packages = dev; };
        windows = pkgs.mkShell { packages = dev ++ [ pkgs.pkgsCross.mingwW64.stdenv.cc pkgs.patchelf ]; PID_LD = pkgs.stdenv.cc.bintools.dynamicLinker; PID_PTHREAD = "${pkgs.pkgsCross.mingwW64.windows.pthreads}/lib"; PID_LIB = pkgs.lib.makeLibraryPath [ pkgs.stdenv.cc.cc.lib pkgs.zlib ]; };
        firmware = pkgs.mkShell {
          packages = with pkgs; [ cmake ninja git python312 python312Packages.pip wget curl unzip patchelf libusb1 ];
          PID_LD = pkgs.stdenv.cc.bintools.dynamicLinker;
          LD_LIBRARY_PATH = pkgs.lib.makeLibraryPath [ pkgs.stdenv.cc.cc.lib pkgs.zlib pkgs.libusb1 ];
        };
      };
    };
}
