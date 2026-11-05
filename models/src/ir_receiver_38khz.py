from cadgen import step

from lib.electronics import ir_receiver_38khz


@step(out="../../flipper_zero/Module_Boards.3dshapes/ir_receiver_38khz.step")
def model():
    return ir_receiver_38khz()


if __name__ == "__main__":
    model()
