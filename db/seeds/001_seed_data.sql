USE memlab_db;

INSERT IGNORE INTO users (id, username, email, password_hash) VALUES
(1, 'ali_demo', 'ali@example.com', 'scrypt:32768:8:1$demo_salt$demo_hash_placeholder'),
(2, 'test_user', 'test@example.com', 'scrypt:32768:8:1$test_salt$test_hash_placeholder');

INSERT IGNORE INTO saved_traces (id, user_id, title, reference_string) VALUES
(1, 1, 'Belady Anomaly Classic', '1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5'),
(2, 1, 'Locality Loop Trace', '7, 0, 1, 2, 0, 3, 0, 4, 2, 3, 0, 3, 2'),
(3, 2, 'Short Test String', '1, 3, 0, 3, 5, 6, 3');

INSERT IGNORE INTO simulation_runs (
    id, user_id, trace_id, algorithm, frame_count,
    reference_string, page_faults, page_hits, hit_ratio, snapshots_json
) VALUES
(
    1, 1, 1, 'FIFO', 3,
    '1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5', 9, 3, 0.2500,
    '[{"step":1,"page":1,"hit":false,"frames":[1]}]'
),
(
    2, 1, 1, 'FIFO', 4,
    '1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5', 10, 2, 0.1667,
    '[{"step":1,"page":1,"hit":false,"frames":[1]}]'
);
