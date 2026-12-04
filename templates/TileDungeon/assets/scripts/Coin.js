// Coin.js —— Tween 做上下浮動（loop + yoyo），被撿起時彈起、放大、熄滅後刪除
{
    start() {
        this.baseY = this.transform.y;
        this.bob = Tween.to(this.transform, { y: this.baseY + 6 }, 0.7, "easeInOutQuad",
                            { loop: true, yoyo: true, delay: Game.random(0, 0.7) });
    },

    // 由 Player 透過 sendMessage("collect") 呼叫
    collect() {
        if (this.taken)
            return;
        this.taken = true;
        this.bob.stop();
        Audio.play("audio/coin.wav", 0.5);
        Events.emit("coinCollected");
        var self = this;
        Tween.to(this.gameObject.getComponent("Light2D"), { intensity: 0 }, 0.25);
        Tween.to(this.transform, { y: this.transform.y + 30, scale: { x: 1.8, y: 1.8 } }, 0.25, "easeOutQuad")
            .then(function () { self.gameObject.destroy(); });
    }
}
