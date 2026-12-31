import AppKit

// Use the same premultiplied BGRA sprite painter as the Windows layered windows.
final class ToyPainter {
    private let art: CGContext
    private let surface: CGContext

    init?(image: NSImage) {
        func context(_ side: Int) -> CGContext? {
            CGContext(data: nil, width: side, height: side, bitsPerComponent: 8,
                      bytesPerRow: 4 * side, space: CGColorSpaceCreateDeviceRGB(),
                      bitmapInfo: CGBitmapInfo.byteOrder32Little.rawValue |
                                  CGImageAlphaInfo.premultipliedFirst.rawValue)
        }
        guard let source = image.cgImage(forProposedRect: nil, context: nil, hints: nil),
              let art = context(Int(ToySize)), let surface = context(2 * Int(PetSize)) else {
            return nil
        }
        art.draw(source, in: CGRect(x: 0, y: 0, width: Int(ToySize), height: Int(ToySize)))
        self.art = art
        self.surface = surface
    }

    func paint(_ draw: (ToyCanvas) -> Void) -> NSImage? {
        // Detach prior snapshots before handing the raw bitmap to the painter.
        surface.clear(CGRect(x: 0, y: 0, width: surface.width, height: surface.height))
        guard let pixels = surface.data, let sheet = art.data else { return nil }
        let canvas = ToyCanvas(bits: pixels.assumingMemoryBound(to: UInt8.self),
                               side: Int32(surface.width),
                               art: UnsafePointer(sheet.assumingMemoryBound(to: UInt8.self)))
        draw(canvas)
        guard let result = surface.makeImage() else { return nil }
        return NSImage(cgImage: result, size: NSSize(width: Int(PetSize), height: Int(PetSize)))
    }
}

func petPanel(_ frame: NSRect) -> NSPanel {
    let panel = NSPanel(contentRect: frame, styleMask: [.borderless, .nonactivatingPanel],
                        backing: .buffered, defer: false)
    panel.isOpaque = false
    panel.backgroundColor = .clear
    panel.hasShadow = false
    panel.hidesOnDeactivate = false
    panel.level = .floating
    panel.animationBehavior = .none
    panel.collectionBehavior = [.canJoinAllSpaces, .fullScreenAuxiliary]
    return panel
}

final class PetView: NSView {
    private let cat: NSImage
    private let atlas: NSImage
    private let run: NSImage
    private let painter: ToyPainter
    private let ground: NSImage
    private let meadow: NSPanel
    private let earplug: NSImage?
    private let restingShadows: NSImage?
    private let stretchedShadows: NSImage?
    private let awayShadows: NSImage?
    private let plug: NSPanel
    private let guide: NSPanel
    private var tile = 0
    private var holdingBand = false
    private var chosenEye: Int32 = -1
    private var right = false
    private var started: TimeInterval = 0

    private enum Mode { case idle, holding, fetching }
    private var mode = Mode.idle
    private var home = NSRect.zero
    private var screenBounds = NSRect.zero
    private var pressed = NSPoint.zero
    private var lastAim = NSPoint.zero
    private var game = Fetch()
    private var animation = petHold(0)
    private var fetchTimer: Timer?

    init(size: NSSize, cat: NSImage, atlas: NSImage, run: NSImage, ground: NSImage, painter: ToyPainter) {
        self.cat = cat
        self.atlas = atlas
        self.run = run
        self.painter = painter
        self.ground = ground
        earplug = painter.paint { toySprite($0, 1, Double(PlugX), Double(PlugY), PlugTilt) }
        restingShadows = painter.paint { toyFloor($0, 1, 1, 1) }
        stretchedShadows = painter.paint { toyFloor($0, 1, 0, 1) }
        awayShadows = painter.paint { toyFloor($0, 0, 1, 0) }
        let rect = NSRect(origin: .zero, size: size)
        meadow = petPanel(rect)
        plug = petPanel(rect)
        guide = petPanel(rect)
        super.init(frame: rect)
        meadow.ignoresMouseEvents = true
        let backdrop = NSImageView(frame: rect)
        backdrop.image = NSImage(size: size, flipped: false) { [weak self] rect in
            guard let self = self else { return false }
            self.ground.draw(in: rect)
            self.awayShadows?.draw(in: rect)
            self.drawBand(0)
            return true
        }
        meadow.contentView = backdrop
        for panel in [plug, guide] {
            panel.ignoresMouseEvents = true
            panel.level = NSWindow.Level(rawValue: NSWindow.Level.floating.rawValue + 1)
            panel.contentView = NSImageView(frame: rect)
        }
    }

    required init?(coder: NSCoder) { return nil }

    override func draw(_ dirtyRect: NSRect) {
        if mode == .fetching && animation.pose >= 0 {
            let i = Int(animation.pose), grid = Int(RunGrid)
            let w = run.size.width / CGFloat(grid)
            let src = NSRect(x: CGFloat(i % grid) * w, y: CGFloat(grid - 1 - i / grid) * w,
                             width: w, height: w)
            NSGraphicsContext.saveGraphicsState()
            if animation.flip != 0 {
                let ctx = NSGraphicsContext.current?.cgContext
                ctx?.translateBy(x: bounds.width, y: 0)
                ctx?.scaleBy(x: -1, y: 1)
            }
            run.draw(in: bounds, from: src, operation: .copy, fraction: 1)
            NSGraphicsContext.restoreGraphicsState()
            return
        }
        if mode == .fetching {
            cat.draw(in: bounds, from: .zero, operation: .copy, fraction: 1)
            return
        }
        ground.draw(in: bounds, from: .zero, operation: .copy, fraction: 1)
        (tile <= 4 || tile >= 51 ? restingShadows : stretchedShadows)?.draw(in: bounds)
        cat.draw(in: bounds)
        if mode == .idle || holdingBand { earplug?.draw(in: bounds) }
        drawBand(tile)
        if holdingBand && animation.hand != 0 && chosenEye >= 0 {
            painter.paint { toyBandGuide($0, chosenEye) }?.draw(in: bounds)
        }
    }

    private func drawBand(_ tile: Int) {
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
        guard mode == .idle, let window = window else { return }
        let p = convert(event.locationInWindow, from: nil)
        let band = petHitsBand(p.x, bounds.height - p.y) != 0
        if band || petHitsPlug(p.x, bounds.height - p.y) != 0 {
            guard tile == 0 else { return }
            pressed = window.convertPoint(toScreen: event.locationInWindow)
            guard let screen = NSScreen.screens.first(where: { $0.frame.contains(pressed) })
                    ?? window.screen else { return }
            home = window.frame
            screenBounds = screen.frame
            holdingBand = band
            mode = .holding
            animation = petHold(0)
            started = ProcessInfo.processInfo.systemUptime
            needsDisplay = true
            let timer = Timer(timeInterval: 1.0 / 60, target: self, selector: #selector(fetchTick(_:)),
                              userInfo: nil, repeats: true)
            fetchTimer = timer
            RunLoop.main.add(timer, forMode: .common)
            timer.fire()
            return
        }
        window.performDrag(with: event)
    }

    private func launchBand() {
        right = chosenEye == 1
        started = ProcessInfo.processInfo.systemUptime
        let timer = Timer(timeInterval: 1.0 / 48, target: self, selector: #selector(advance(_:)),
                          userInfo: nil, repeats: true)
        RunLoop.main.add(timer, forMode: .common)
        timer.fire()
    }

    private func aim(_ p: NSPoint) {
        if holdingBand {
            chosenEye = petEye(p.x - pressed.x, pressed.y - p.y)
            return
        }
        game = petAim(p.x - pressed.x, pressed.y - p.y, screenBounds.minX - home.minX,
                      home.maxY - screenBounds.maxY, screenBounds.maxX - home.minX,
                      home.maxY - screenBounds.minY)
    }

    override func mouseUp(with event: NSEvent) {
        guard mode == .holding, let window = window else { return }
        aim(window.convertPoint(toScreen: event.locationInWindow))
        let now = ProcessInfo.processInfo.systemUptime
        let ready = (now - started) * 1000 >= Double(HoldMs)
        if holdingBand {
            endFetch()
            if ready && chosenEye >= 0 { launchBand() }
            return
        }
        guard ready && game.aimed != 0 else {
            endFetch()
            return
        }
        mode = .fetching
        meadow.setFrameOrigin(home.origin)
        meadow.order(.below, relativeTo: window.windowNumber)
        started = now
        fetchTimer?.fire()
    }

    private func endFetch() {
        fetchTimer?.invalidate()
        fetchTimer = nil
        mode = .idle
        holdingBand = false
        tile = 0
        meadow.orderOut(nil)
        plug.orderOut(nil)
        guide.orderOut(nil)
        window?.setFrameOrigin(home.origin)
        needsDisplay = true
    }

    private func overlay(_ panel: NSPanel, at center: PetPoint, layer: Int32) {
        let image = painter.paint { toyOverlay($0, game, animation, layer) }
        (panel.contentView as? NSImageView)?.image = image
        panel.setFrameOrigin(NSPoint(x: home.midX + center.x - bounds.width,
                                     y: home.midY - center.y))
        if !panel.isVisible { panel.orderFrontRegardless() }
    }

    @objc private func fetchTick(_ timer: Timer) {
        let ms = (ProcessInfo.processInfo.systemUptime - started) * 1000
        if mode == .holding {
            let cursor = NSEvent.mouseLocation
            if animation.charge == 1 && cursor == lastAim { return }
            lastAim = cursor
            aim(cursor)
            animation = petHold(ms)
            if holdingBand {
                tile = Int(petStretch(ms))
                needsDisplay = true
                return
            }
        } else {
            animation = petFetch(game, ms)
            if animation.done != 0 { endFetch(); return }
            window?.setFrameOrigin(NSPoint(x: home.minX + animation.cat.x,
                                           y: home.minY - animation.cat.y))
            needsDisplay = true
        }
        overlay(plug, at: animation.plug, layer: 1)
        if animation.aiming != 0 && animation.hand != 0 && game.aimed != 0 {
            overlay(guide, at: game.target, layer: 2)
        } else if animation.hand == 2 {
            overlay(guide, at: PetPoint(x: Double(PlugX), y: Double(PlugY)), layer: 2)
        } else if guide.isVisible {
            guide.orderOut(nil)
        }
    }

    @objc private func advance(_ timer: Timer) {
        let elapsed = ProcessInfo.processInfo.systemUptime - started
        let frame = Int(petFrame(Int32(clamping: Int(ReleaseMs) + Int(elapsed * 1000)), right ? 1 : 0))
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
              let runURL = Bundle.main.url(forResource: "Fetch", withExtension: "png"),
              let run = NSImage(contentsOf: runURL), run.isValid,
              let toyURL = Bundle.main.url(forResource: "Toy", withExtension: "png"),
              let toy = NSImage(contentsOf: toyURL), let painter = ToyPainter(image: toy),
              let groundURL = Bundle.main.url(forResource: "Ground", withExtension: "png"),
              let ground = NSImage(contentsOf: groundURL), ground.isValid,
              let screen = NSScreen.main else {
            NSLog("无法加载暹罗猫图片或找不到可用屏幕。")
            NSApp.terminate(nil)
            return
        }

        let desktop = screen.visibleFrame
        let size = CGFloat(PetSize)
        let frame = NSRect(x: desktop.maxX - size - 24, y: desktop.minY + 12,
                           width: size, height: size)
        let panel = petPanel(frame)
        let view = PetView(size: frame.size, cat: image, atlas: atlas, run: run, ground: ground, painter: painter)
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
