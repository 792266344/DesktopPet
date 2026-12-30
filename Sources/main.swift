import AppKit

final class PetView: NSImageView {
    // A grab should work even while the user is working in another app.
    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }

    override func mouseDown(with event: NSEvent) {
        // Let the window server track the grab point, including across displays.
        window?.performDrag(with: event)
    }
}

final class AppDelegate: NSObject, NSApplicationDelegate {
    private var pet: NSPanel?

    func applicationDidFinishLaunching(_ notification: Notification) {
        guard let url = Bundle.main.url(forResource: "Siamese", withExtension: "png"),
              let image = NSImage(contentsOf: url), image.isValid,
              let screen = NSScreen.main else {
            NSLog("无法加载暹罗猫图片或找不到可用屏幕。")
            NSApp.terminate(nil)
            return
        }

        let desktop = screen.visibleFrame
        let size: CGFloat = 200
        let frame = NSRect(x: desktop.maxX - size - 24, y: desktop.minY + 12,
                           width: size, height: size)
        let panel = NSPanel(contentRect: frame, styleMask: [.borderless, .nonactivatingPanel],
                            backing: .buffered, defer: false)
        panel.isOpaque = false
        panel.backgroundColor = .clear
        panel.hasShadow = false
        panel.hidesOnDeactivate = false
        panel.level = .floating
        panel.collectionBehavior = [.canJoinAllSpaces, .fullScreenAuxiliary]

        let view = PetView(frame: NSRect(origin: .zero, size: frame.size))
        view.image = image
        view.imageScaling = .scaleProportionallyUpOrDown
        let menu = NSMenu()
        let quit = menu.addItem(withTitle: "退出桌宠", action: #selector(NSApplication.terminate(_:)),
                                keyEquivalent: "")
        quit.target = NSApp
        view.menu = menu
        panel.contentView = view
        pet = panel
        panel.orderFrontRegardless()
    }
}

let app = NSApplication.shared
let delegate = AppDelegate()
app.delegate = delegate
app.run()
