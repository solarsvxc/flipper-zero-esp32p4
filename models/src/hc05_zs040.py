from cadgen import step

from lib.electronics import hc05_zs040


@step(out="../../flipper_zero/Module_Boards.3dshapes/hc05_zs040.step")
def model():
    return hc05_zs040()


if __name__ == "__main__":
    model()

