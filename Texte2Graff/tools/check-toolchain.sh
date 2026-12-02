#!/usr/bin/env bash
# Vérifie la chaîne de compilation du conteneur :
# 1. une DLL Windows x64 C++ autonome (imports système uniquement) avec un export C non décoré ;
# 2. un exécutable Linux natif avec ASan/UBSan, pour les tests du cœur.
set -euo pipefail
out=build/check
mkdir -p "$out"

cat > "$out/probe.cpp" <<'EOF'
#include <string>
#include <vector>
#include <thread>
extern "C" __declspec(dllexport) int plugMainProbe(int x) {
  std::vector<std::string> v{"tag", "bombe"};
  int n = 0; std::thread t([&]{ n = static_cast<int>(v.size()); }); t.join();
  return x + n;
}
EOF
x86_64-w64-mingw32-g++ -std=c++17 -O2 -shared -static -static-libgcc -static-libstdc++ \
  -o "$out/probe.dll" "$out/probe.cpp"

echo "== DLL Windows x64 =="
x86_64-w64-mingw32-objdump -f "$out/probe.dll" | grep -E "file format|architecture"
echo "-- imports (doivent être des DLL système uniquement) --"
imports=$(x86_64-w64-mingw32-objdump -p "$out/probe.dll" | awk '/DLL Name:/ {print $3}' | sort -u)
echo "$imports"
if echo "$imports" | grep -qiE 'libstdc|libgcc|libwinpthread'; then
  echo "ECHEC : la DLL dépend d'une DLL MinGW" >&2; exit 1
fi
echo "-- export --"
x86_64-w64-mingw32-objdump -p "$out/probe.dll" | grep -A3 "\[Ordinal/Name Pointer\]" | grep plugMainProbe

echo "== Linux natif + sanitizers =="
cat > "$out/native.cpp" <<'EOF'
#include <cstdio>
#include <vector>
int main() { std::vector<float> v(1024, 1.f); float s = 0; for (float f : v) s += f; std::printf("somme=%g\n", s); return s == 1024.f ? 0 : 1; }
EOF
g++ -std=c++17 -g -fsanitize=address,undefined -o "$out/native" "$out/native.cpp"
"$out/native"
clang++ --version | head -1
cmake --version | head -1
echo "OK : chaîne de compilation prête"
