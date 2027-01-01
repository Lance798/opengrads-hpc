"""%grads and %%grads."""
import re

from IPython.core.magic import Magics, line_cell_magic, line_magic, magics_class
from IPython.core.magic_arguments import argument, magic_arguments, parse_argstring
from IPython.display import display

from .session import GradsError

# These never draw. Any other word may be a script, so the picture is shown after it.
SILENT = {"q", "query", "set", "open", "sdfopen", "xdfopen", "bpopen", "define", "undefine",
          "close", "modify", "sdfwrite", "gxprint", "printim", "help", "quit"}


def _draws(commands):
    return any(line.split()[0].lower() not in SILENT and not re.match(r"\w+\s*=", line)
               and line[0] not in "*!" for line in map(str.strip, commands.splitlines()) if line)


@magics_class
class GradsMagics(Magics):
    def __init__(self, shell, ga):
        super().__init__(shell)
        self.ga = ga

    @magic_arguments()
    @argument("--gs", action="store_true",
              help="The cell is in the script language, as in a .gs file. Found out without it "
                   "if a line begins with a quote.")
    @argument("-n", "--no-plot", action="store_true", help="Do not show the picture.")
    @argument("-w", "--width", type=int, default=700, help="Width of the picture; 700 by default.")
    @argument("-k", "--black", action="store_true", help="A black background.")
    @line_cell_magic
    def grads(self, line, cell=None):
        """GrADS commands: %grads for one, %%grads for a cell. The options are for cells."""
        if cell is None:
            args, text = parse_argstring(self.grads, ""), line
        else:
            args, text = parse_argstring(self.grads, line), cell
        script = args.gs or cell is not None and re.search(r"^\s*['\"]", text, re.M)
        try:
            (self.ga.script if script else self.ga)(text, each=print)
        except GradsError as error:
            error.printed = bool(error.output)
            raise
        if not self.ga.running:
            if text.strip().lower() != "quit":
                print("GrADS has quit, as the script says. Without 'quit' in it, its files stay "
                      "open and the picture is shown here.")
        elif not args.no_plot and (script or _draws(text)):
            picture = self.ga.show(2*args.width, "black" if args.black else "white")
            if picture is not None:
                display(picture)

    @line_magic
    def grads_restart(self, line):
        """Start GrADS anew, with options of its command line: %grads_restart -p -j 8"""
        self.ga.restart(line)
