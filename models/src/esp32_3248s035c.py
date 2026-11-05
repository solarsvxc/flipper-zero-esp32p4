from cadgen import step

from lib.electronics import esp32_3248s035c


@step(out="../../flipper_zero/Module_Boards.3dshapes/esp32_3248s035c.step")
def model():
    return esp32_3248s035c()


if __name__ == "__main__":
    model()

