from cadgen import step

from lib.electronics import ir_a73b_transmitter


@step(out="../../flipper_zero/Module_Boards.3dshapes/ir_a73b_transmitter.step")
def model():
    return ir_a73b_transmitter()


if __name__ == "__main__":
    model()
