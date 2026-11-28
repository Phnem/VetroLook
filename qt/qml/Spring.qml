import QtQuick

// A damped spring with unit mass, the same model as Compose's
// spring(dampingRatio, stiffness), so Vetro Collection's motion tokens carry
// over number for number. It runs only while moving: a settled spring costs
// no frames.
//
// The clock is a running NumberAnimation rather than FrameAnimation: an
// ordinary animation keeps the render loop's animation driver awake, and in
// this Qt build a FrameAnimation started later never received a frame.
Item {
    id: spring
    property real target: 0
    property real value: target
    property real velocity: 0
    property real stiffness: 503.6     // MotionTokens.menuPop
    property real dampingRatio: 0.72
    property real precision: 0.001
    readonly property bool moving: clock.running
    width: 0
    height: 0

    // Jumps to `to` without motion. The target is left alone: assigning it
    // here would break the binding that drives it.
    function snap(to: real) {
        value = to
        velocity = 0
        if (value !== target)
            start()
        else
            clock.stop()
    }
    function start() {
        if (clock.running)
            return
        last = 0
        elapsed = 0
        clock.start()
    }

    onTargetChanged: if (value !== target) start()

    property real elapsed: 0   // milliseconds since the clock started
    property real last: 0
    onElapsedChanged: {
        if (!clock.running)
            return
        const dt = Math.min((elapsed - last) / 1000, 1 / 30)
        last = elapsed
        if (dt <= 0)
            return
        const steps = Math.max(1, Math.ceil(dt * 480))
        const h = dt / steps
        const k = stiffness
        const c = 2 * dampingRatio * Math.sqrt(k)
        let x = value
        let v = velocity
        for (let i = 0; i < steps; ++i) {
            v += (-k * (x - target) - c * v) * h
            x += v * h
        }
        if (Math.abs(x - target) < precision && Math.abs(v) < precision * 20) {
            x = target
            v = 0
            clock.stop()
        }
        velocity = v
        value = x
    }

    NumberAnimation {
        id: clock
        target: spring
        property: "elapsed"
        from: 0
        to: 3600000
        duration: 3600000
    }
}
