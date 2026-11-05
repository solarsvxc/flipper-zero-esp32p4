from cadgen import step

from lib.electronics import esp32_s3_devkitc_n16r8


@step(out="../../flipper_zero/Module_Boards.3dshapes/esp32_s3_devkitc_1_n16r8.step")
def model():
    return esp32_s3_devkitc_n16r8()


if __name__ == "__main__":
    model()
