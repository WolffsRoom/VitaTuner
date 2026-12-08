cmake_minimum_required(VERSION 3.16)
project(VitaTunerInstaller C)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)
set(COMMON "$ENV{VITASDK}/share/gcc-arm-vita-eabi/samples/common")
add_executable(installer main.c "${COMMON}/debugScreen.c")
target_include_directories(installer PRIVATE "${COMMON}")
target_compile_options(installer PRIVATE -O2 -Wall -Wextra)
target_link_libraries(installer SceDisplay_stub SceCtrl_stub ScePower_stub)
vita_create_self(eboot.bin installer UNSAFE)
vita_create_vpk(VitaTuner-Installer-v0.46.2.vpk VTIN00001 eboot.bin VERSION "00.46" NAME "VitaTuner Installer"
  FILE "payload/00.bin" "payload/00.bin"
  FILE "payload/01.bin" "payload/01.bin"
  FILE "payload/02.bin" "payload/02.bin"
  FILE "payload/03.bin" "payload/03.bin"
  FILE "payload/04.bin" "payload/04.bin"
  FILE "payload/05.bin" "payload/05.bin"
  FILE "payload/06.bin" "payload/06.bin"
  FILE "payload/07.bin" "payload/07.bin"
  FILE "payload/08.bin" "payload/08.bin"
  FILE "payload/09.bin" "payload/09.bin"
  FILE "payload/10.bin" "payload/10.bin"
  FILE "payload/11.bin" "payload/11.bin"
  FILE "payload/12.bin" "payload/12.bin"
  FILE "payload/13.bin" "payload/13.bin"
  FILE "payload/14.bin" "payload/14.bin"
  FILE "payload/15.bin" "payload/15.bin"
  FILE "payload/16.bin" "payload/16.bin"
  FILE "payload/17.bin" "payload/17.bin"
  FILE "payload/18.bin" "payload/18.bin"
  FILE "payload/19.bin" "payload/19.bin"
  FILE "payload/20.bin" "payload/20.bin"
  FILE "payload/21.bin" "payload/21.bin"
  FILE "payload/22.bin" "payload/22.bin"
  FILE "payload/23.bin" "payload/23.bin"
)
