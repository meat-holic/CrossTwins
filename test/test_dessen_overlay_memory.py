import unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]/"src/activities/plugins"
APP=(ROOT/"DessenAppActivity.cpp").read_text(encoding="utf-8")
NET=(ROOT/"CrosspointServices.cpp").read_text(encoding="utf-8")

class OverlayMemoryTests(unittest.TestCase):
    def test_refresh(self):
        render=APP.split("void DessenAppActivity::render(",1)[1]
        show = APP.split("void DessenAppActivity::showFrame()", 1)[1].split("void DessenAppActivity::render(", 1)[0]
        self.assertIn("mappedInput.hasTouch() && storeOverlayFrame()", show)
        self.assertIn("mappedInput.hasTouch() && storeOverlayFrame()", render)
        self.assertIn("showFrame();", render)
        self.assertNotIn("renderer.storeBwBuffer()",render)
    def test_reserve(self):
        helper=APP.split("bool DessenAppActivity::storeOverlayFrame()",1)[1].split("void DessenAppActivity::openKeyboard()",1)[0]
        self.assertIn("renderer.getBufferSize() + reserve",helper)
        self.assertIn("ESP.getMaxAllocHeap() < 8000",helper)
        self.assertLess(helper.index("return false;"),helper.index("renderer.storeBwBuffer()"))
    def test_keyboard(self):
        keyboard=APP.split("void DessenAppActivity::openKeyboard()",1)[1].split("void DessenAppActivity::loop()",1)[0]
        self.assertIn("if (!frameStored) frameStored = storeOverlayFrame();",keyboard)
    def test_network(self):
        loop=APP.split("void DessenAppActivity::loop()",1)[1]
        self.assertLess(loop.index("services->needsNetworkHeap()"),loop.index("services->serviceAsyncWork()"))
    def test_direct_activity_exit_releases_frame(self):
        on_exit = APP.split("void DessenAppActivity::onExit()", 1)[1].split("void DessenAppActivity::leaveApp", 1)[0]
        self.assertIn("releaseOverlayFrame();", on_exit)
        release = APP.split("void DessenAppActivity::releaseOverlayFrame()", 1)[1].split("void DessenAppActivity::onExit", 1)[0]
        self.assertIn("if (!frameStored) return;", release)
        self.assertIn("renderer.discardStoredBwBuffer();", release)
        self.assertIn("frameStored = false;", release)
        convert = NET.split("int CrosspointServices::imageConvert(", 1)[1].split("// ---- launcher", 1)[0]
        self.assertIn("releaseFrame_(frameOwner_)", convert)
        self.assertNotIn("discardStoredBwBuffer()", convert)

    def test_end_notification_leaves_native_completion_available(self):
        reader = (ROOT.parent / "reader" / "ReaderActivity.cpp").read_text(encoding="utf-8")
        finish = reader.split("bool ReaderActivity::handleEndOfBookReached()", 1)[1].split("#if FREEINK_CAP_TOUCH", 1)[0]
        self.assertIn("pluginevents::emit(pluginevents::Event::ReaderEnd", finish)
        self.assertIn("requestUpdate();", finish)
        self.assertNotIn("onReturnFromEndOfBook()", finish)

    def test_wifi(self):
        self.assertNotIn("WiFi.mode(WIFI_STA);",NET)
        self.assertRegex(NET,r"if \(!WiFi.mode\(WIFI_STA\)\) \{\s*result_ = DSN_ERR_IO;\s*break;")

if __name__=="__main__":
    unittest.main()
