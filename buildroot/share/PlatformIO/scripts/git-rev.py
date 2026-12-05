#
# git-rev.py
# Define GIT_REV as the short git commit of the source, with "+" when Marlin/ has
# uncommitted changes, so the LCD's About page and M115 say exactly what is flashed.
#
import pioutil
if pioutil.is_pio_build():
    import subprocess
    Import("env")
    def git(*args):
        try:
            return subprocess.check_output(["git", *args], cwd=env["PROJECT_DIR"], stderr=subprocess.DEVNULL).decode().strip()
        except Exception:
            return ""
    rev = git("rev-parse", "--short=7", "HEAD") or "nogit"
    if git("status", "--porcelain", "--untracked-files=no", "--", "Marlin"):
        rev += "+"
    env.Append(CPPDEFINES=[("GIT_REV", env.StringifyMacro(rev))])
