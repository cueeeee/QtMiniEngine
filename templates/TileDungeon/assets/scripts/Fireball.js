// Fireball.js —— 直線飛行的火球。圖層是 Projectile：
// Collision Matrix 設定它不會碰到 Player / Pickup / 其他火球，只會碰到牆壁（Ground）和敵人（Enemy）
{
    speed: 520,
    lifetime: 1.2,
    dirX: 1,
    dirY: 0,

    update(dt) {
        this.rigidbody.vx = this.dirX * this.speed;
        this.rigidbody.vy = this.dirY * this.speed;
        this.lifetime -= dt;
        if (this.lifetime <= 0)
            this.explode();
    },

    onTriggerEnter(other) {
        if (other.tag === "Enemy")
            other.sendMessage("hit", 1, this.dirX, this.dirY);
        this.explode();
    },

    explode() {
        if (this.done)
            return;
        this.done = true;
        Scene.instantiate("prefabs/Sparks.prefab", this.transform.x, this.transform.y);
        this.gameObject.destroy();
    }
}
