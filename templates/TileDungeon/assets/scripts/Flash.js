// Flash.js —— 特效用：光源亮度用 Tween 淡出，時間到自動刪除
{
    lifetime: 0.4,

    start() {
        var light = this.gameObject.getComponent("Light2D");
        if (light)
            Tween.to(light, { intensity: 0 }, this.lifetime, "easeOutQuad");
        var self = this;
        Timer.after(this.lifetime + 0.3, function () { self.gameObject.destroy(); });
    }
}
