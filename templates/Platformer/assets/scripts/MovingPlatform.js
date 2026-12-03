// MovingPlatform.js —— 來回移動的平台（站在上面會被帶著走）
{
    distance: 200,     // 移動距離
    period: 4,         // 來回一次幾秒
    vertical: true,    // true = 上下，false = 左右

    start() {
        this.originX = this.transform.x;
        this.originY = this.transform.y;
        this.t = 0;
    },

    update(dt) {
        this.t += dt;
        var offset = (1 - Math.cos(this.t * 2 * Math.PI / this.period)) / 2 * this.distance;
        if (this.vertical)
            this.transform.y = this.originY + offset;
        else
            this.transform.x = this.originX + offset;
    }
}
