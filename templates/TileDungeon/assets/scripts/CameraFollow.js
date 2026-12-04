// CameraFollow.js —— 平滑跟隨，並限制在地圖範圍內（在 lateUpdate 做，物理移動之後）
{
    target: "Player",
    smooth: 7,
    minX: -288,
    maxX: 288,
    minY: -114,
    maxY: 114,

    start() {
        this.follow = Scene.find(this.target);
        if (this.follow) {
            this.transform.x = Mathf.clamp(this.follow.x, this.minX, this.maxX);
            this.transform.y = Mathf.clamp(this.follow.y, this.minY, this.maxY);
        }
    },

    lateUpdate(dt) {
        if (!this.follow || !this.follow.alive)
            return;
        var k = 1 - Math.exp(-this.smooth * dt);
        this.transform.x += (Mathf.clamp(this.follow.x, this.minX, this.maxX) - this.transform.x) * k;
        this.transform.y += (Mathf.clamp(this.follow.y, this.minY, this.maxY) - this.transform.y) * k;
    }
}
