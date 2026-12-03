// Asteroid.js —— 往下掉、旋轉、被子彈打 hp 次就爆炸
{
    hp: 3,
    minSpeed: 80,
    maxSpeed: 200,

    start() {
        this.rigidbody.vy = -Game.random(this.minSpeed, this.maxSpeed);
        this.rigidbody.vx = Game.random(-40, 40);
        this.spin = Game.random(-120, 120);
        var s = Game.random(0.7, 1.4);
        this.transform.scale = { x: s, y: s };
        this.points = Math.round(10 * s);
        this.manager = Scene.find("GameManager").getScript("GameManager");
    },

    update(dt) {
        this.transform.rotation += this.spin * dt;
        // 被打到時閃白光，慢慢恢復
        if (this.flash > 0) {
            this.flash -= dt;
            this.sprite.color = this.flash > 0 ? "#ff9090" : "#ffffff";
        }
        if (this.transform.y < -340)
            this.gameObject.destroy();
    },

    onTriggerEnter(other) {
        if (other.tag !== "Bullet")
            return;
        other.destroy();
        this.hp--;
        this.flash = 0.08;
        Audio.play("audio/hit.wav", 0.4);
        if (this.hp <= 0) {
            Scene.instantiate("prefabs/Explosion.prefab", this.gameObject.x, this.gameObject.y);
            Audio.play("audio/explosion.wav", 0.6);
            Screen.shake(5, 0.2);
            this.manager.addScore(this.points);
            this.gameObject.destroy();
        }
    }
}
