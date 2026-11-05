from cadgen import step

from lib.electronics import xl3608_boost_module


@step(out="../../flipper_zero/Module_Boards.3dshapes/xl3608_boost_module.step")
def model():
    return xl3608_boost_module()


if __name__ == "__main__":
    model()

