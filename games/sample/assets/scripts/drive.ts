import { findEntity, type Entity, type Quat, type Script } from "gengine";

const RADIUS = 5; // of the circle, in metres
const SPEED = 3; // metres per second
const WHEEL_RADIUS = 0.43;

function aroundY(angle: number): Quat {
    return { x: 0, y: Math.sin(angle / 2), z: 0, w: Math.cos(angle / 2) };
}

/** Drives its entity in a circle around the origin. */
export default class Drive implements Script {
    private angle = 0;

    constructor(private readonly entity: Entity) {
        // The wheels turn in C++ (the Spin component); the script only sets how fast.
        for (const name of ["Wheels", "Wheels.001"]) {
            findEntity(name)?.set("Spin", { radians_per_second: SPEED / WHEEL_RADIUS });
        }
    }

    update(dt: number): void {
        this.angle += (SPEED / RADIUS) * dt;
        this.entity.set("Transform", {
            translation: { x: Math.sin(this.angle) * RADIUS, y: 0, z: Math.cos(this.angle) * RADIUS },
            rotation: aroundY(this.angle + Math.PI / 2),
        });
    }
}
