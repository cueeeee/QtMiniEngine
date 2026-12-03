// Patrol.js —— 敵人在起點左右 range 的範圍內來回走
{
    range: 120,
    speed: 90,

    start() {
        this.startX = this.transform.x;
        this.dir = 1;
    },

    update(dt) {
        this.transform.x += this.dir * this.speed * dt;
        var offset = this.transform.x - this.startX;
        if (Math.abs(offset) > this.range) {
            this.transform.x = this.startX + Math.sign(offset) * this.range;
            this.dir = -this.dir;
        }
        this.sprite.flipX = this.dir < 0;
    }
}
