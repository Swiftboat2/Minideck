# La librería USB del core arduino-esp32 4.x compila USBHostMSC, que incluye FS.h, pero el
# Library Dependency Finder de PlatformIO no le pasa la ruta de FS. Se agrega de forma global.
import os

Import("env")  # noqa: F821  (lo inyecta PlatformIO)

framework_dir = env.PioPlatform().get_package_dir("framework-arduinoespressif32")  # noqa: F821
if framework_dir:
    env.Append(CPPPATH=[os.path.join(framework_dir, "libraries", "FS", "src")])  # noqa: F821
