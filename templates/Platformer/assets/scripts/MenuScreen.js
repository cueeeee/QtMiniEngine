// MenuScreen.js —— 主選單顯示最佳紀錄（Storage 永久保存）
{
    start() {
        var best = Storage.getItem("bestTime", 0);
        this.text.text = best > 0 ? "最佳紀錄：" + best.toFixed(1) + " 秒" : "最佳紀錄：還沒有";
    },

    update(dt) {
        if (Input.getKeyDown("enter") || Input.getKeyDown("space"))
            Scene.load("Main");
    }
}
