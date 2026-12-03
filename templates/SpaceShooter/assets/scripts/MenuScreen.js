// MenuScreen.js —— 顯示最高分；Enter 也能開始
{
    start() {
        this.text.text = "HIGH SCORE " + Storage.getItem("highScore", 0);
    },

    update(dt) {
        if (Input.getKeyDown("enter"))
            Scene.load("Game");
    }
}
