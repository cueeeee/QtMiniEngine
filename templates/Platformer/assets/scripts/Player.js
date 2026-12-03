// Player.js —— 左右移動、跳躍、吃金幣、踩敵人、碰到旗子過關
// 用到：Rigidbody2D、SpriteAnimator（切換 idle/run/jump 動畫）、Audio、Prefab、Screen.shake
{
    speed: 320,
    jumpForce: 780,
    fallLimit: -800,

    start() {
        this.manager = Scene.find("GameManager").getScript("GameManager");
        this.anim = this.gameObject.getComponent("SpriteAnimator");
    },

    update(dt) {
        var move = Input.getAxis("Horizontal");          // ← → 或 A D
        this.rigidbody.vx = move * this.speed;
        if (move !== 0)
            this.sprite.flipX = move < 0;                 // 面向移動方向

        var jump = Input.getKeyDown("space") || Input.getKeyDown("up") || Input.getKeyDown("w");
        if (jump && this.rigidbody.isGrounded) {
            this.rigidbody.vy = this.jumpForce;
            Audio.play("audio/jump.wav", 0.5);
        }
        // 提早放開跳躍鍵 → 跳低一點（手感更好）
        if (Input.getKeyUp("space") && this.rigidbody.vy > 0)
            this.rigidbody.vy = this.rigidbody.vy * 0.5;

        // 動畫：在空中 = jump，有移動 = run，否則 idle
        if (!this.rigidbody.isGrounded)
            this.anim.clip = "jump";
        else
            this.anim.clip = move !== 0 ? "run" : "idle";

        if (this.transform.y < this.fallLimit)
            this.die("掉下去了！");
        if (Input.getKeyDown("escape"))
            Scene.load("Menu");
    },

    die(reason) {
        Debug.log(reason + " 重新開始");
        Audio.play("audio/hurt.wav", 0.6);
        Scene.reload();
    },

    onTriggerEnter(other) {
        if (other.tag === "Coin") {
            Scene.instantiate("prefabs/CoinBurst.prefab", other.x, other.y);   // 粒子特效 Prefab
            other.destroy();
            this.manager.addCoin();
        } else if (other.tag === "Enemy") {
            // 從上方落下 → 踩扁敵人；否則 → 失敗
            if (this.rigidbody.vy < 0 && this.gameObject.y > other.y + 15) {
                Scene.instantiate("prefabs/StompDust.prefab", other.x, other.y);
                other.destroy();
                this.rigidbody.vy = this.jumpForce * 0.6;
                Audio.play("audio/stomp.wav", 0.8);
                Screen.shake(6, 0.25);
            } else {
                Screen.shake(12, 0.3);
                this.die("被敵人碰到了！");
            }
        } else if (other.tag === "Goal") {
            this.manager.win();
        }
    }
}
