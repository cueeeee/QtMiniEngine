// Player.js —— 俯視角八方向移動、Space 發射火球、受傷後短暫無敵、身上帶著光源（Light2D）
// 用到：Rigidbody2D、SpriteAnimator、Prefab、Events、Tween、Screen.shake
{
    speed: 220,
    maxHp: 3,
    fireCooldown: 0.3,

    start() {
        this.hp = this.maxHp;
        this.facing = { x: 1, y: 0 };
        this.cool = 0;
        this.invuln = 0;
        this.knock = { x: 0, y: 0 };
        this.dead = false;
        this.frozen = false;
        this.anim = this.gameObject.getComponent("SpriteAnimator");
        this.light = this.gameObject.getComponent("Light2D");
    },

    update(dt) {
        // 光源半徑微微呼吸
        this.light.radius = 210 + Math.sin(Time.time * 3) * 10;
        if (this.dead || this.frozen) {
            this.rigidbody.vx = 0;
            this.rigidbody.vy = 0;
            return;
        }
        var mx = Input.getAxis("Horizontal"), my = Input.getAxis("Vertical");
        var len = Math.sqrt(mx * mx + my * my);
        if (len > 1) { mx /= len; my /= len; }            // 斜走不會比較快
        if (len > 0.01) {
            this.facing = { x: mx / Math.max(len, 1e-6), y: my / Math.max(len, 1e-6) };
            if (mx !== 0)
                this.sprite.flipX = mx < 0;
            this.anim.clip = "walk";
        } else {
            this.anim.clip = "idle";
        }
        // 擊退速度逐漸衰減
        var decay = Math.exp(-10 * dt);
        this.knock.x *= decay;
        this.knock.y *= decay;
        this.rigidbody.vx = mx * this.speed + this.knock.x;
        this.rigidbody.vy = my * this.speed + this.knock.y;

        this.cool -= dt;
        if ((Input.getKeyDown("space") || Input.getKeyDown("j")) && this.cool <= 0)
            this.shoot();

        // 無敵時間：閃爍
        if (this.invuln > 0) {
            this.invuln -= dt;
            this.sprite.color = Math.floor(this.invuln * 14) % 2 === 0 ? "#ffffff" : "#60ffffff";
            if (this.invuln <= 0)
                this.sprite.color = "#ffffff";
        }
    },

    shoot() {
        var fb = Scene.instantiate("prefabs/Fireball.prefab",
                                   this.transform.x + this.facing.x * 24, this.transform.y + this.facing.y * 24);
        var s = fb.getScript("Fireball");
        s.dirX = this.facing.x;
        s.dirY = this.facing.y;
        Audio.play("audio/fire.wav", 0.45);
        this.cool = this.fireCooldown;
    },

    // 由 Slime 透過 sendMessage("hurt", x, y) 呼叫
    hurt(fromX, fromY) {
        if (this.invuln > 0 || this.dead || this.frozen)
            return;
        this.hp--;
        this.invuln = 1.0;
        var dx = this.transform.x - fromX, dy = this.transform.y - fromY;
        var d = Math.max(1, Math.sqrt(dx * dx + dy * dy));
        this.knock = { x: dx / d * 420, y: dy / d * 420 };
        Screen.shake(8, 0.25);
        Audio.play("audio/hurt.wav", 0.6);
        Events.emit("hpChanged", this.hp, this.maxHp);
        if (this.hp <= 0) {
            this.dead = true;
            this.sprite.color = "#ffffff";
            this.anim.playing = false;
            Tween.to(this.transform, { rotation: 90 }, 0.5, "easeOutBounce");
            Tween.to(this.light, { intensity: 0.25 }, 1.0, "easeOutQuad");
            Events.emit("playerDied");
        }
    },

    onTriggerEnter(other) {
        if (other.tag === "Coin")
            other.sendMessage("collect");
        else if (other.tag === "Exit" && !this.dead)
            Events.emit("reachedExit");
    }
}
