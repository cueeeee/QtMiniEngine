// Slime.js —— 史萊姆 AI：
//   1. 用 Physics.raycast + 圖層遮罩判斷「看不看得到玩家」（牆壁會擋住視線）
//   2. 看得到就追，看不到就在原地附近亂逛
//   3. 碰到玩家：Physics.overlapCircle 只找 Player 圖層，用 sendMessage 讓玩家受傷
//   4. 按 G 打開除錯繪圖（Draw）：綠線 = 看得到、紅線 = 被擋住
{
    speed: 60,
    chaseSpeed: 115,
    sight: 300,
    hp: 2,

    start() {
        this.player = Scene.find("Player");
        this.home = { x: this.transform.x, y: this.transform.y };
        this.dir = this.randomDir();
        this.wander = Game.random(0.5, 2);
        this.knock = { x: 0, y: 0 };
        this.seeMask = Physics.mask(["Ground", "Player"]);
        this.playerMask = Physics.mask(["Player"]);
    },

    randomDir() {
        var a = Game.random(0, Math.PI * 2);
        return { x: Math.cos(a), y: Math.sin(a) };
    },

    canSee() {
        if (!this.player || !this.player.alive)
            return false;
        var dx = this.player.x - this.transform.x, dy = this.player.y - this.transform.y;
        var d = Math.sqrt(dx * dx + dy * dy);
        if (d > this.sight || d < 1)
            return false;
        var hit = Physics.raycast(this.transform.x, this.transform.y, dx / d, dy / d, d + 30,
                                  this.gameObject, false, this.seeMask);
        var sees = hit !== null && hit.gameObject.tag === "Player";
        Draw.line(this.transform.x, this.transform.y, hit ? hit.x : this.player.x, hit ? hit.y : this.player.y,
                  sees ? "#50ff78" : "#ff5050", 1.5);
        return sees;
    },

    update(dt) {
        if (this.dead)
            return;
        var vx = 0, vy = 0;
        if (this.canSee()) {
            var dx = this.player.x - this.transform.x, dy = this.player.y - this.transform.y;
            var d = Math.max(1, Math.sqrt(dx * dx + dy * dy));
            vx = dx / d * this.chaseSpeed;
            vy = dy / d * this.chaseSpeed;
        } else {
            this.wander -= dt;
            var hx = this.home.x - this.transform.x, hy = this.home.y - this.transform.y;
            if (this.wander <= 0) {
                this.wander = Game.random(1.0, 2.5);
                var far = Math.sqrt(hx * hx + hy * hy) > 120;
                this.dir = far ? { x: hx / Math.sqrt(hx * hx + hy * hy), y: hy / Math.sqrt(hx * hx + hy * hy) }
                               : (Math.random() < 0.3 ? { x: 0, y: 0 } : this.randomDir());
            }
            vx = this.dir.x * this.speed;
            vy = this.dir.y * this.speed;
        }
        var decay = Math.exp(-8 * dt);
        this.knock.x *= decay;
        this.knock.y *= decay;
        this.rigidbody.vx = vx + this.knock.x;
        this.rigidbody.vy = vy + this.knock.y;
        if (Math.abs(vx) > 1)
            this.sprite.flipX = vx < 0;

        Draw.circle(this.transform.x, this.transform.y, this.sight, "#405a78", 1);
        Draw.text(this.transform.x - 10, this.transform.y + 34, "HP " + this.hp, "#c8ffd0");

        // 碰到玩家就讓玩家受傷（玩家自己有無敵時間）
        if (Physics.overlapCircle(this.transform.x, this.transform.y - 4, 22, this.playerMask).length > 0)
            this.player.sendMessage("hurt", this.transform.x, this.transform.y);
    },

    // 由 Fireball 透過 sendMessage("hit", damage, dirX, dirY) 呼叫
    hit(damage, dirX, dirY) {
        if (this.dead)
            return;
        this.hp -= damage;
        this.knock = { x: dirX * 320, y: dirY * 320 };
        Audio.play("audio/hit.wav", 0.5);
        var t = this.transform;
        Tween.to(t, { scale: { x: 1.35, y: 0.7 } }, 0.07).then(function () {
            Tween.to(t, { scale: { x: 1, y: 1 } }, 0.25, "easeOutElastic");
        });
        if (this.hp <= 0)
            this.die();
    },

    die() {
        this.dead = true;
        this.rigidbody.vx = 0;
        this.rigidbody.vy = 0;
        this.gameObject.getComponent("BoxCollider2D").enabled = false;
        Audio.play("audio/splat.wav", 0.6);
        Scene.instantiate("prefabs/SlimeSplat.prefab", this.transform.x, this.transform.y);
        Events.emit("slimeDied");
        var self = this;
        Tween.to(this.transform, { scale: { x: 0, y: 0 } }, 0.3, "easeInBack")
            .then(function () { self.gameObject.destroy(); });
    }
}
