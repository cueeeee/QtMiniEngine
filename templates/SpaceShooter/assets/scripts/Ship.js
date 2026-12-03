// Ship.js —— 移動、射擊（產生 Bullet Prefab）、被隕石撞到就爆炸
{
    speed: 420,
    fireRate: 8,          // 每秒幾發

    start() {
        this.cooldown = 0;
        this.manager = Scene.find("GameManager").getScript("GameManager");
    },

    update(dt) {
        // 移動：直接設定速度（Rigidbody2D 有阻力，放開會慢慢停）
        var h = Input.getAxis("Horizontal"), v = Input.getAxis("Vertical");
        if (h !== 0) this.rigidbody.vx = h * this.speed;
        if (v !== 0) this.rigidbody.vy = v * this.speed;
        // 限制在畫面內
        this.transform.x = Mathf.clamp(this.transform.x, -450, 450);
        this.transform.y = Mathf.clamp(this.transform.y, -240, 240);
        // 傾斜一點，看起來比較有速度感
        this.transform.rotation = Mathf.lerp(this.transform.rotation, -h * 15, dt * 10);

        this.cooldown -= dt;
        var fire = Input.getKey("space") || Input.getMouseButton(0);
        if (fire && this.cooldown <= 0) {
            this.cooldown = 1 / this.fireRate;
            Scene.instantiate("prefabs/Bullet.prefab", this.transform.x, this.transform.y + 34);
            Audio.play("audio/laser.wav", 0.35);
        }
    },

    onTriggerEnter(other) {
        if (other.tag !== "Asteroid")
            return;
        Scene.instantiate("prefabs/Explosion.prefab", this.gameObject.x, this.gameObject.y);
        Audio.play("audio/explosion.wav", 0.9);
        Screen.shake(18, 0.6);
        this.manager.gameOver();
        this.gameObject.destroy();
    }
}
