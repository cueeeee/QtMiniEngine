// Coin.js —— 上下浮動 + 假裝旋轉（改變 X 縮放）
{
    spinSpeed: 4,
    bobHeight: 6,

    start() {
        this.baseY = this.transform.y;
        this.phase = Game.random(0, 6.28);
    },

    update(dt) {
        this.phase += dt * this.spinSpeed;
        this.transform.y = this.baseY + Math.sin(this.phase) * this.bobHeight;
        this.transform.scale = { x: Math.max(0.15, Math.abs(Math.cos(this.phase))), y: 1 };
    }
}
