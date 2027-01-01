"""GrADS in Jupyter notebooks. `%load_ext opengrads_hpc` adds %grads and %%grads;
`from opengrads_hpc import ga` is the same GrADS, for Python."""
from .session import Grads, GradsError

__all__ = ["Grads", "GradsError", "ga"]

ga = Grads()    # starts with its first command


def load_ipython_extension(shell):
    from .magics import GradsMagics
    shell.register_magics(GradsMagics(shell, ga))
