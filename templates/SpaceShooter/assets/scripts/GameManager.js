// GameManager.js —— 產生隕石（越來越快）、分數、最高分（Storage）、暫停（Time.timeScale）、Game Over
{
    spawnInterval: 1.2,

    start() {
        this.score = 0;
        this.timer = 0;
        this.elapsed = 0;
        this.over = false;
        this.high = Storage.getItem("highScore", 0);
        this.scoreText = Scene.find("ScoreText").getComponent("TextRenderer");
        Scene.find("HighText").getComponent("TextRenderer").text = "HIGH " + this.high;
        Time.timeScale = 1;
    },

    update(dt) {
        if (Input.getKeyDown("escape") && !this.over) {
            var paused = Time.timeScale === 0;
            Time.timeScale = paused ? 1 : 0;           // timeScale = 0 → 遊戲時間停止
            Scene.find("PauseText").active = !paused;
        }
        if (this.over)
            return;
        this.elapsed += dt;
        this.timer += dt;
        var interval = Math.max(0.25, this.spawnInterval - this.elapsed * 0.02);   // 越來越難
        if (this.timer >= interval) {
            this.timer = 0;
            Scene.instantiate("prefabs/Asteroid.prefab", Game.random(-440, 440), 330);
        }
    },

    addScore(points) {
        this.score += points;
        this.scoreText.text = "SCORE " + this.score;
    },

    gameOver() {
        this.over = true;
        Audio.play("audio/gameover.wav", 0.7);
        if (this.score > this.high) {
            Storage.setItem("highScore", this.score);
            this.high = this.score;
        }
        Scene.find("FinalScore").getComponent("TextRenderer").text =
            "SCORE " + this.score + "　　HIGH " + this.high;
        Scene.find("GameOver").active = true;
    }
}
