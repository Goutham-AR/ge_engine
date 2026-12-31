import { findEntity, input, type Entity, type Quat, type Script } from "gengine";

const SPEED = 3; // metres per second
const TURN_SPEED = 1.5; // radians per second
const WHEEL_RADIUS = 0.43;

function aroundY(angle: number): Quat {
    return { x: 0, y: Math.sin(angle / 2), z: 0, w: Math.cos(angle / 2) };
}

/** W/S drive forward and back, A/D turn left and right. */
export default class Drive implements Script {
    private heading = Math.PI / 2;
    private readonly wheels = [findEntity("Wheels"), findEntity("Wheels.001")];

    constructor(private readonly entity: Entity) {}

    update(dt: number): void {
        const speed = SPEED * (Number(input.isDown("W")) - Number(input.isDown("S")));
        const turn = Number(input.isDown("A")) - Number(input.isDown("D"));
        this.heading += turn * TURN_SPEED * dt;

        const transform = this.entity.get("Transform");
        if (!transform) return;
        const { translation } = transform;
        translation.x += Math.sin(this.heading) * speed * dt;
        translation.z += Math.cos(this.heading) * speed * dt;
        this.entity.set("Transform", { translation, rotation: aroundY(this.heading) });

        // C++ applies Spin in the next frame.
        for (const wheel of this.wheels) {
            wheel?.set("Spin", { radians_per_second: speed / WHEEL_RADIUS });
        }
    }
}
