// MenuShip.js —— 主選單上飄浮的太空船
{
    start() {
        this.baseY = this.transform.y;
    },

    update(dt) {
        this.transform.y = this.baseY + Math.sin(Time.time * 2) * 12;
        this.transform.rotation = Math.sin(Time.time * 1.3) * 6;
    }
}
