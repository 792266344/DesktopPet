import AppKit

final class PetView: NSView {
    private let cat: NSImage
    private let atlas: NSImage
    private var tile = 0
    private var nextRight = false
    private var right = false
    private var started: TimeInterval = 0

    init(size: NSSize, cat: NSImage, atlas: NSImage) {
        self.cat = cat
        self.atlas = atlas
        super.init(frame: NSRect(origin: .zero, size: size))
    }

    required init?(coder: NSCoder) { return nil }

    override func draw(_ dirtyRect: NSRect) {
        // Copying the base also clears transparent pixels from the previous frame.
        cat.draw(in: bounds, from: .zero, operation: .copy, fraction: 1)
        let columns = Int(TilesPerRow)
        let width = atlas.size.width / CGFloat(columns)
        let source = NSRect(x: CGFloat(tile % columns) * width,
                            y: CGFloat(columns - 1 - tile / columns) * width,
                            width: width, height: width)
        let side = bounds.width * CGFloat(TileSize) / CGFloat(PetSize)
        atlas.draw(in: NSRect(x: 0, y: 0, width: side, height: side),
                   from: source, operation: .sourceOver, fraction: 1)
    }

    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }

    override func mouseDown(with event: NSEvent) {
        let p = convert(event.locationInWindow, from: nil)
        guard petHitsBand(Double(p.x), Double(p.y)) != 0 else {
            window?.performDrag(with: event)
            return
        }

        guard tile == 0 else { return }
        let flags = event.modifierFlags
        right = !flags.contains(.shift) && (flags.contains(.option) || nextRight)
        nextRight = !right
        started = ProcessInfo.processInfo.systemUptime
        let timer = Timer(timeInterval: 1.0 / 48, target: self, selector: #selector(advance(_:)),
                          userInfo: nil, repeats: true)
        RunLoop.main.add(timer, forMode: .common)
        timer.fire()
    }

    @objc private func advance(_ timer: Timer) {
        let elapsed = ProcessInfo.processInfo.systemUptime - started
        let frame = Int(petFrame(Int32(clamping: Int(elapsed * 1000)), right ? 1 : 0))
        if frame == 0 { timer.invalidate() }
        if frame != tile {
            tile = frame
            needsDisplay = true
        }
    }
}

final class AppDelegate: NSObject, NSApplicationDelegate {
    private var pet: NSPanel?

    func applicationDidFinishLaunching(_ notification: Notification) {
        guard let url = Bundle.main.url(forResource: "Siamese", withExtension: "png"),
              let image = NSImage(contentsOf: url), image.isValid,
              let atlasURL = Bundle.main.url(forResource: "Interaction", withExtension: "png"),
              let atlas = NSImage(contentsOf: atlasURL), atlas.isValid,
              let screen = NSScreen.main else {
            NSLog("无法加载暹罗猫图片或找不到可用屏幕。")
            NSApp.terminate(nil)
            return
        }

        let desktop = screen.visibleFrame
        let size = CGFloat(PetSize)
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

        let view = PetView(size: frame.size, cat: image, atlas: atlas)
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
