// GameManager.js —— 用 Events 把關卡串起來：金幣數、開門、血量 UI、勝利 / 失敗；按 G 切換除錯繪圖
// 其他腳本只負責 Events.emit(...)，不需要知道 GameManager 的存在
{
    doorCoins: 4,

    start() {
        this.coins = 0;
        this.kills = 0;
        this.time = 0;
        this.ended = false;
        this.total = Scene.findAllWithTag("Coin").length;
        this.coinText = Scene.find("CoinText").getComponent("TextRenderer");
        this.hpText = Scene.find("HpText").getComponent("TextRenderer");
        this.hint = Scene.find("HintText").getComponent("TextRenderer");
        Draw.enabled = false;

        var self = this;
        Events.on("coinCollected", function () { self.onCoin(); });
        Events.on("hpChanged", function (hp, max) { self.showHp(hp, max); });
        Events.on("slimeDied", function () { self.kills++; });
        Events.on("playerDied", function () { self.end(false); });
        Events.on("reachedExit", function () { self.onExit(); });

        this.showCoins();
        this.showHp(3, 3);
        this.say("Collect " + this.doorCoins + " coins to open the door", 4);
    },

    update(dt) {
        if (!this.ended)
            this.time += dt;
        if (Input.getKeyDown("g")) {
            Draw.enabled = !Draw.enabled;
            this.say(Draw.enabled ? "Debug view ON: lines of sight, sight radius, HP" : "Debug view OFF", 2);
        }
        if (this.ended && Input.getKeyDown("enter"))
            Scene.reload();
    },

    // 提示文字：Timer 等幾秒後，用 Tween 把顏色的 alpha 淡到 0
    say(msg, seconds) {
        this.hint.text = msg;
        this.hint.color = "#ffffe9a8";
        if (this.hintFade)
            this.hintFade.stop();
        Timer.cancel(this.hintTimer);
        var self = this;
        this.hintTimer = Timer.after(seconds, function () {
            self.hintFade = Tween.to(self.hint, { color: "#00ffe9a8" }, 0.8);
        });
    },

    showCoins() {
        this.coinText.text = "Coins " + this.coins + "/" + this.total;
    },

    showHp(hp, max) {
        var s = "HP ";
        for (var i = 0; i < max; i++)
            s += i < hp ? "\u2665 " : "\u2661 ";
        this.hpText.text = s;
    },

    onCoin() {
        this.coins++;
        this.showCoins();
        if (this.coins === this.doorCoins) {
            Events.emit("openDoor");
            this.say("The door is open!", 3);
        } else if (this.coins === this.total) {
            this.say("All coins collected. Find the stairs!", 3);
        }
    },

    onExit() {
        if (this.ended)
            return;
        if (this.coins < this.total) {
            this.say("The stairs are sealed: " + (this.total - this.coins) + " coin(s) left", 2.5);
            return;
        }
        this.end(true);
    },

    end(win) {
        if (this.ended)
            return;
        this.ended = true;
        Timer.cancel(this.hintTimer);
        this.hint.text = "";
        var player = Scene.find("Player");
        if (player && win)
            player.getScript("Player").frozen = true;
        Audio.play(win ? "audio/win.wav" : "audio/lose.wav", 0.6);
        var self = this;
        Timer.after(win ? 0.2 : 1.0, function () {
            var panel = Scene.find("EndPanel");
            panel.active = true;
            var title = Scene.find("EndTitle").getComponent("TextRenderer");
            title.text = win ? "ESCAPED!" : "YOU DIED";
            title.color = win ? "#ffd860" : "#ff6060";
            Scene.find("EndInfo").getComponent("TextRenderer").text =
                "Coins " + self.coins + "/" + self.total + "     Slimes " + self.kills + "     Time " + self.time.toFixed(1) + " s";
            // 面板淡入、標題彈出來
            var bg = panel.getComponent("SpriteRenderer");
            bg.color = "#00100c18";
            Tween.to(bg, { color: "#d8100c18" }, 0.4);
            var tt = Scene.find("EndTitle").transform;
            tt.scale = { x: 0.3, y: 0.3 };
            Tween.to(tt, { scale: { x: 1, y: 1 } }, 0.6, "easeOutBack");
        });
    }
}
