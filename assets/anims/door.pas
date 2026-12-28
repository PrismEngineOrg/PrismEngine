meta {
    space: "2D",
    fps: 60,
    version: 1
}

anim DoorSlide() {
    let door = create<Node2D>("ExitDoor")
    door.pos = vec2(0, 1.2)
    door.pos = lerp(vec2(0, 1.2), vec2(2.6, 1.2), 0.6s, easeOutCubic)
    wait 0.6s
}
