// GameManager.js —— 金幣數、計時、UI 更新、過關存最佳紀錄
{
    start() {
        this.coins = 0;
        this.total = Scene.findAllWithTag("Coin").length;
        this.startTime = Time.time;
        this.ui = Scene.find("ScoreText").getComponent("TextRenderer");
        this.timeUi = Scene.find("TimeText").getComponent("TextRenderer");
        this.sfx = this.gameObject.getComponent("AudioSource");
        this.refresh();
    },

    update(dt) {
        this.timeUi.text = (Time.time - this.startTime).toFixed(1) + " 秒";
    },

    addCoin() {
        this.coins++;
        this.sfx.play = true;            // AudioSource 元件播放
        this.refresh();
    },

    refresh() {
        this.ui.text = "金幣 " + this.coins + " / " + this.total;
    },

    win() {
        // GameData：跨場景暫存；Storage：永久保存（關掉遊戲也還在）
        GameData.coins = this.coins;
        GameData.total = this.total;
        GameData.time = Time.time - this.startTime;
        Scene.load("Win");
    }
}
