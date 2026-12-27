# PlatformIO post-build step: one image for address 0x0 (bootloader + partitions + app), .pio/build/<env>/merged.bin
Import("env")  # noqa: F821


def merge(source, target, env):
    images = [str(x) for pair in env["FLASH_EXTRA_IMAGES"] for x in pair]
    return env.Execute(env.VerboseAction(" ".join(
        ['"$OBJCOPY"', "--chip", "esp32s3", "merge-bin", "-o", '"$BUILD_DIR/merged.bin"']
        + [f'"{x}"' for x in images] + ["$ESP32_APP_OFFSET", '"$BUILD_DIR/${PROGNAME}.bin"']), "Merging into merged.bin"))


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", merge)  # noqa: F821
env.NoCache("$BUILD_DIR/${PROGNAME}.bin")  # a cached one would skip the merge
