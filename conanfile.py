from conan import ConanFile
from conan.tools.cmake import CMake, CMakeToolchain, cmake_layout


class vroomgis(ConanFile):
    name = "anote"
    version = "1.2"
    settings = "os", "compiler", "build_type", "arch"
    generators = "CMakeDeps"

    # requires = [
    #     "wxwidgets/3.3.3",
    #     "gdal/3.10.3@terranum-conan+gdal/stable",
    #     "libdeflate/1.19",
    #     "proj/9.3.1",
    #     "libtiff/4.7.0",
    #     "sqlite3/3.45.0",
    # ]

    options = {
        "build_tests": [True, False],
        "build_apps": [True, False],
    }
    default_options = {
        "build_tests": True,
        "build_apps": True,
        "libmount/*:shared": True, # sinon conflit avec libgdal
    }


    def requirements(self):
        self.requires("wxwidgets/3.3.4")
        # Les binaires ConanCenter de gdal/3.13.3 (et arrow/26) sont compilés en
        # C++20 : passer "-s gdal/*:compiler.cppstd=gnu20 -s arrow/*:compiler.cppstd=gnu20"
        # (ou "=20" avec msvc), voir README.
        self.requires("gdal/3.13.3")

        # Alignement sur les binaires gdal/3.13.3 et wxwidgets/3.3.4 de ConanCenter
        # (versions utilisées pour leur package_id).
        self.requires("arrow/26.0.1", override=True)
        self.requires("boost/1.91.0", override=True)
        self.requires("libcurl/8.23.0")
        self.requires("expat/2.11.0", override=True)
        if self.settings.os == "Linux":
            # Le binaire Linux de wxwidgets/3.3.4 a été construit avec pango 1.57,
            # wayland 1.24 et cette révision de gtk/3.24.51.
            self.requires("pango/1.57.0", override=True)
            self.requires("wayland/1.24.0", override=True)
            self.requires("gtk/3.24.51#aeb1ddb4060af7179dd61c5070d829a4", override=True)

        # vroomDrawer's About dialog includes these libraries' version headers.
        if self.options.build_apps:
            self.requires("geos/3.12.0")
            self.requires("proj/9.3.1")

        if self.options.build_tests:
            self.requires("gtest/1.18.0")

    def layout(self):
        cmake_layout(self)

    def generate(self):
        toolchain = CMakeToolchain(self)
        toolchain.variables["BUILD_VROOMGIS_WITH_CONAN"] = True
        toolchain.variables["BUILD_TESTS"] = bool(self.options.build_tests)
        toolchain.variables["BUILD_APPS"] = bool(self.options.build_apps)
        toolchain.generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()
