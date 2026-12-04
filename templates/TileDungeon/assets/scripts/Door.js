// Door.js —— 等待 "openDoor" 事件（Events.once 只聽一次），用 Tween 把門收起來並關掉碰撞
{
    start() {
        var self = this;
        Events.once("openDoor", function () { self.open(); });
    },

    open() {
        Audio.play("audio/door.wav", 0.7);
        Screen.shake(5, 0.4);
        this.gameObject.getComponent("BoxCollider2D").enabled = false;
        Tween.to(this.sprite, { size: { x: 96, y: 6 } }, 0.7, "easeInCubic");
        Tween.to(this.transform, { y: this.transform.y + 21 }, 0.7, "easeInCubic");
    }
}
