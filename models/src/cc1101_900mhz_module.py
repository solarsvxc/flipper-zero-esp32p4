from cadgen import step

from lib.electronics import cc1101_900mhz_module


@step(out="../../flipper_zero/Module_Boards.3dshapes/cc1101_900mhz_module.step")
def model():
    return cc1101_900mhz_module()


if __name__ == "__main__":
    model()
