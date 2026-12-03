// AutoDestroy.js —— 經過 lifetime 秒後刪除自己
{
    lifetime: 5,

    start() {
        this.age = 0;
    },

    update(dt) {
        this.age += dt;
        if (this.age > this.lifetime)
            this.gameObject.destroy();
    }
}
