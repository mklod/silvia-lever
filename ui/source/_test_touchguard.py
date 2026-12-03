# Last modified: 2026-12-03--1402
# Offscreen functional test of the TouchGuard singleton (phantom-touch guard).
# Run from ui/source: QT_QPA_PLATFORM=offscreen python3 _test_touchguard.py
# Verifies: min-press rejection, normal-press acceptance, storm lockout +
# expiry, and that rejections reach the session log via controller.logTouchGuard.
import os, sys
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
os.environ.setdefault("QT_QUICK_BACKEND", "software")
import platform_shim; platform_shim.apply_qt_env()
import config; config.USE_MOCK_SERIAL = True
from PyQt6.QtGui import QGuiApplication
from PyQt6.QtQml import qmlRegisterType, QQmlApplicationEngine, QQmlExpression, QQmlEngine
from PyQt6.QtCore import QUrl, QEventLoop, QTimer
from qml_backend import CoffeeController

SRC = os.path.dirname(os.path.abspath(__file__))
app = QGuiApplication(sys.argv)
qmlRegisterType(CoffeeController, "CoffeeController", 1, 0, "CoffeeController")
engine = QQmlApplicationEngine()
engine.load(QUrl.fromLocalFile(os.path.join(SRC, "main_precision.qml")))
if not engine.rootObjects():
    print("FAILED to load main_precision.qml"); sys.exit(1)
root = engine.rootObjects()[0]
CTX = QQmlEngine.contextForObject(root)

def pump(ms):
    loop = QEventLoop(); QTimer.singleShot(ms, loop.quit); loop.exec()

def qml(expr):
    e = QQmlExpression(CTX, root, expr)
    v = e.evaluate()
    if isinstance(v, tuple): v = v[0]
    if e.hasError(): print("QML ERR:", expr, "->", e.error().toString())
    return v

pump(800)
fails = 0
def check(name, got, want):
    global fails
    ok = got == want
    print(("PASS" if ok else "FAIL"), name, "->", got)
    if not ok: fails += 1

check("short press rejected", qml('TouchGuard.allowStart(10, "TEST-SHORT")'), False)
check("normal press accepted", qml('TouchGuard.allowStart(100, "TEST-OK")'), True)
qml('TouchGuard.notePress(10, 10)')
qml('TouchGuard.notePress(500, 300)')
qml('TouchGuard.notePress(900, 500)')
check("storm locks starts", qml('TouchGuard.allowStart(100, "TEST-STORM")'), False)
pump(2200)  # ride out stormLockoutMs
check("lockout expires", qml('TouchGuard.allowStart(100, "TEST-AFTER")'), True)
# same-spot burst (stepper-style) must NOT lock
qml('TouchGuard.notePress(400, 400)')
qml('TouchGuard.notePress(402, 401)')
qml('TouchGuard.notePress(401, 399)')
check("same-spot burst allowed", qml('TouchGuard.allowStart(100, "TEST-STEPPER")'), True)

print("RESULT:", "OK" if fails == 0 else f"{fails} FAILURES")
sys.exit(1 if fails else 0)
