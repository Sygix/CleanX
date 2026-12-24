if [ -x "$PWD/.toolchain/bin/clang" ]; then export BLOOD_CC="$PWD/.toolchain/bin/clang"; fi
if command -v mise >/dev/null; then PATH="$(mise where github:anomalyco/blood):$PATH"; export PATH; fi
