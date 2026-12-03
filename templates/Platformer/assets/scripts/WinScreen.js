// WinScreen.js —— 顯示成績、更新最佳紀錄
{
    start() {
        var coins = GameData.coins || 0;
        var total = GameData.total || 0;
        var time = GameData.time || 0;
        Scene.find("Result").getComponent("TextRenderer").text =
            "金幣 " + coins + " / " + total + "　　時間 " + time.toFixed(1) + " 秒";

        var best = Storage.getItem("bestTime", 0);
        var record = Scene.find("Record").getComponent("TextRenderer");
        if (time > 0 && (best === 0 || time < best)) {
            Storage.setItem("bestTime", time);
            record.text = "★ 新紀錄！";
        } else if (best > 0) {
            record.text = "最佳紀錄 " + best.toFixed(1) + " 秒";
        }
    },

    update(dt) {
        this.transform.rotation = Math.sin(Time.time * 2) * 4;
        var s = 1 + Math.sin(Time.time * 4) * 0.04;
        this.transform.scale = { x: s, y: s };
        if (Input.getKeyDown("r") || Input.getKeyDown("enter"))
            Scene.load("Main");
        if (Input.getKeyDown("escape"))
            Scene.load("Menu");
    }
}
