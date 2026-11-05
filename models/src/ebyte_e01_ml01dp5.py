from cadgen import step

from lib.electronics import ebyte_e01_ml01dp5


@step(out="../../flipper_zero/Module_Boards.3dshapes/ebyte_e01_ml01dp5.step")
def model():
    return ebyte_e01_ml01dp5()


if __name__ == "__main__":
    model()

