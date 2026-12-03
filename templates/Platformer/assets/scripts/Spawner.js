// Spawner.js —— 每隔一段時間複製（instantiate）停用中的模板物件：方塊或球
{
    interval: 0.3,

    start() {
        this.timer = 0;
        this.colors = ["#ff6b6b", "#feca57", "#48dbfb", "#1dd1a1", "#ff9ff3", "#a29bfe"];
    },

    update(dt) {
        this.timer += dt;
        if (this.timer < this.interval)
            return;
        this.timer = 0;
        var template = Game.random(0, 1) < 0.5 ? "BoxTemplate" : "BallTemplate";
        var obj = Scene.instantiate(template, Game.random(-420, 420), 330);
        if (obj) {
            obj.getComponent("SpriteRenderer").color = this.colors[Math.floor(Game.random(0, this.colors.length))];
            obj.getComponent("Rigidbody2D").vx = Game.random(-150, 150);
        }
    }
}
