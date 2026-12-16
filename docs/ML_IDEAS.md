# Machine learning ideas

Possible uses of `dataset/classroom_dataset.csv` in the Machine Learning for IoT course. None of these models has been trained yet. Columns and labels are described in [DATA_DICTIONARY.md](DATA_DICTIONARY.md).

The file is in long format (one row per reading). For most models, first pivot it to one row per `timestamp` with one column per device and metric, and fill the short gaps left by missing readings.

| Idea | Type | Inputs | Target | Metric |
|---|---|---|---|---|
| Occupancy | classification | 4 motion sensors, 5 light sensors, temperature, humidity | `occupied` | F1 score |
| Anomaly detection | classification or unsupervised | all sensor values and their recent change | `anomaly` | precision and recall |
| Temperature forecast | regression | past temperature, humidity, motion, hour of day | temperature 1 hour later | mean absolute error |

## Points to watch

- **Split by time, not at random.** Neighbouring rows are almost identical, so a random split gives results that are too good. For example, train on the first two days and test on the third.
- **Do not use label columns as inputs.** `people`, `lighting_action`, `comfort_alert` and `humidity_alert` would reveal the answer.
- **Anomalies are rare** (about 2 % of rows), so accuracy alone is misleading.
- **Compare with a simple baseline**, such as "occupied if any motion in the last 15 minutes", or "temperature in one hour = temperature now".
- **The data is simulated** and covers three weekdays. A model must be checked on real readings before any claim about a real classroom.
