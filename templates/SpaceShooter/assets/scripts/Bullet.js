// Bullet.js —— 往上飛，飛出畫面就刪除
{
    speed: 750,

    start() {
        this.rigidbody.vy = this.speed;
    },

    update(dt) {
        if (this.transform.y > 320)
            this.gameObject.destroy();
    }
}
