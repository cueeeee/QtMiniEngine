// CameraFollow.js —— 攝影機平滑跟隨目標（在 lateUpdate 裡做，物理移動之後）
{
    target: "Player",
    smooth: 6,
    offsetY: 60,
    minX: -50,
    maxX: 2200,
    minY: -40,

    start() {
        this.follow = Scene.find(this.target);
        if (this.follow) {
            this.transform.x = Mathf.clamp(this.follow.x, this.minX, this.maxX);
        }
    },

    lateUpdate(dt) {
        if (!this.follow || !this.follow.alive)
            return;
        var k = 1 - Math.exp(-this.smooth * dt);
        var tx = Mathf.clamp(this.follow.x, this.minX, this.maxX);
        var ty = Math.max(this.follow.y + this.offsetY, this.minY);
        this.transform.x += (tx - this.transform.x) * k;
        this.transform.y += (ty - this.transform.y) * k;
    }
}
