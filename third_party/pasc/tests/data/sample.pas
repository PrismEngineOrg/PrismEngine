meta {
    space: "2D",
    fps: 60,
    version: 1
}

anim EmbeddedWalk() {
    let hero = create<Sprite>("Hero")
    hero.pos = vec2(10, 20)
    wait 0.5s
    hero.pos = lerp(vec2(10, 20), vec2(110, 20), 0.5s, easeOutQuad)
    wait 0.5s
}
