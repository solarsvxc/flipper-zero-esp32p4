from cadgen import step

from lib.electronics import esp32_p4_core_dev_kit


@step(out="../../flipper_zero/Module_Boards.3dshapes/esp32_p4_core_dev_kit.step")
def model():
    return esp32_p4_core_dev_kit()


if __name__ == "__main__":
    model()

