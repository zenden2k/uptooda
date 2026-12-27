from conan import ConanFile
from conan.errors import ConanInvalidConfiguration


class ImageUploaderRecipe(ConanFile):
    # Binary configuration
    settings = "os", "compiler", "build_type", "arch"
    generators = "CMakeToolchain", "CMakeDeps"
    default_options = {
        "libcurl/*:with_libssh2": True,
        "libcurl/*:with_libidn": True,
        "ffmpeg/*:shared": False,
		"ffmpeg/*:disable_all_encoders": True,
		"ffmpeg/*:disable_all_muxers": True,
		"ffmpeg/*:with_programs": False,
		# Frame grabbing only needs local files. RTSP and SDP both pull in rtsp.o.
		"ffmpeg/*:disable_all_protocols": True,
		"ffmpeg/*:enable_protocols": "file",
		"ffmpeg/*:disable_demuxers": "rtsp,sdp,rtp,sap",
		"ffmpeg/*:with_libmp3lame": False,
		"ffmpeg/*:with_libfdk_aac": False,
		"ffmpeg/*:avdevice": False,
		"ffmpeg/*:avfilter": False,
		"ffmpeg/*:with_freetype": False,
		"ffmpeg/*:with_openjpeg": False,
		"ffmpeg/*:with_vorbis": False,
		"ffmpeg/*:with_opus": False,
		"ffmpeg/*:with_libx264": False,
		"ffmpeg/*:with_libvpx": False,
		"ffmpeg/*:with_libiconv": False,
		"ffmpeg/*:with_libx265": False,
		"ffmpeg/*:with_openh264": False,
		"libheif/*:with_dav1d": True,
        "boost/*:without_cobalt": True
    }

    def configure(self):
        if self.settings.os != "Windows":
            self.options["ffmpeg/*"].with_vaapi = False
            self.options["ffmpeg/*"].with_vdpau = False
            self.options["ffmpeg/*"].with_vulkan = False
            self.options["ffmpeg/*"].with_libalsa = False
            self.options["ffmpeg/*"].with_xcb = False
            self.options["ffmpeg/*"].with_pulse = False
            self.options["ffmpeg/*"].with_libaom = False
            self.options["ffmpeg/*"].with_xlib = False
            
        if self.settings.os == "Windows" and self.settings.arch == "armv8":
            # OpenSSL 4 uses clang-cl for ARM64 assembly even with MSVC.
            if self.settings.compiler == "msvc":
                self.options["openssl/*"].extra_build_opts = "no-asm"
            self.options["libheif/*"].with_dav1d = False
            self.options["ffmpeg/*"].with_asm = False
            self.options["ffmpeg/*"].with_libdav1d = False
            self.options["ffmpeg/*"].with_libsvtav1 = False
            self.options["megaio/*"].with_mediainfo = False

        #if self.settings.os != "Windows" or self.settings.arch != "armv8":
        #    self.options["libcurl/*"].with_libidn = True
        #if self.settings.os == "Windows":
        #   self.options["qt/*"].qtimageformats = True    
            
#    def validate(self):
#        if self.info.settings.os == "Macos" and self.info.settings.arch == "armv8":
#            raise ConanInvalidConfiguration("ARM v8 not supported")

    def requirements(self):
        self.requires("boost/1.91.0")
        self.requires("libcurl/8.24.0")
        self.requires("libssh2/1.11.1", force=True)
        self.requires("pcre/8.45")
        self.requires("uriparser/1.0.2")
        self.requires("zlib/1.3.2")
        self.requires("minizip/1.3.2")
        self.requires("jsoncpp/1.9.6")
        self.requires("sqlite3/3.54.0")
        self.requires("base64/0.5.2")
        self.requires("glog/0.7.1")
        #self.requires("glog/0.6.0@zenden2k/stable")
        self.requires("libwebp/1.6.0", force=True)
        self.requires("gtest/1.18.0")
        self.requires("gumbo-parser/0.10.1@zenden2k/stable")
        self.requires("squirrel/3.0.0@zenden2k/stable")
        self.requires("tinyxml2/11.0.0", force=True)
        self.requires("ffmpeg/9.1")
        self.requires("libidn2/2.3.8", force=True)

        self.requires("openssl/4.1.1", force=True)
        self.requires("xxhash/0.8.3")

        if self.settings.os == "Windows" and self.settings.arch == "armv8":
            pass
        else:
            self.requires("megaio/9.2.0")
            #self.requires("openssl/3.3.2")
            self.requires("libmediainfo/26.01@zenden2k/stable",force=True)
            self.requires("dav1d/1.4.3", force=True)
            self.requires("xz_utils/5.8.3", force=True)

        if self.settings.os == "Windows":
            self.requires("base-classes/1.0.0@zenden2k/stable")
            self.requires("libheif/1.23.4") # v1.16.2 is broken (not loading avif files), v1.19.5 requires cpp20

            #self.requires("qt/5.15.16")

    def layout(self):
        # We make the assumption that if the compiler is msvc the
        # CMake generator is multi-config
        #if self.settings.get_safe("compiler") == "msvc":
        #    multi = True
        #else:
        multi = False          

        self.folders.build = "build" if multi else f"build/{str(self.settings.build_type)}"
        self.folders.generators = "build"
