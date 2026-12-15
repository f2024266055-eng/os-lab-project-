CREATE DATABASE IF NOT EXISTS memlab_db
  CHARACTER SET utf8mb4
  COLLATE utf8mb4_unicode_ci;

USE memlab_db;

CREATE TABLE IF NOT EXISTS users (
    id INT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
    username VARCHAR(60) NOT NULL UNIQUE,
    email VARCHAR(120) NOT NULL UNIQUE,
    password_hash VARCHAR(255) NOT NULL,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS saved_traces (
    id INT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
    user_id INT UNSIGNED NOT NULL,
    title VARCHAR(120) NOT NULL,
    reference_string VARCHAR(1000) NOT NULL,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    INDEX idx_saved_traces_user_id (user_id),
    CONSTRAINT fk_saved_traces_user
        FOREIGN KEY (user_id) REFERENCES users(id)
        ON DELETE CASCADE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS simulation_runs (
    id INT UNSIGNED AUTO_INCREMENT PRIMARY KEY,
    user_id INT UNSIGNED NOT NULL,
    trace_id INT UNSIGNED NULL,
    algorithm ENUM('FIFO', 'LRU', 'OPTIMAL', 'CLOCK') NOT NULL,
    frame_count INT UNSIGNED NOT NULL,
    reference_string VARCHAR(1000) NOT NULL,
    page_faults INT UNSIGNED NOT NULL,
    page_hits INT UNSIGNED NOT NULL,
    hit_ratio DECIMAL(6, 4) NOT NULL,
    snapshots_json LONGTEXT NOT NULL,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_sim_runs_user_id (user_id),
    INDEX idx_sim_runs_trace_id (trace_id),
    CONSTRAINT fk_sim_runs_user
        FOREIGN KEY (user_id) REFERENCES users(id)
        ON DELETE CASCADE,
    CONSTRAINT fk_sim_runs_trace
        FOREIGN KEY (trace_id) REFERENCES saved_traces(id)
        ON DELETE SET NULL
) ENGINE=InnoDB;
