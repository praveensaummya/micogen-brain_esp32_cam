# Filename Format Update

## Changed From:
`/sensor_data_YYYYMMDD_HHMM.csv`

## Changed To:
`/se_data_YYYYMMDD_HHMM.csv`

## Examples:
- `/se_data_20260102_1030.csv` (10:30 batch)
- `/se_data_20260102_1035.csv` (10:35 batch)
- `/se_data_20260102_1040.csv` (10:40 batch)

## Updated Serial Output Examples:

### File Creation:
```
📁 Generating initial filename: /se_data_20260102_1030.csv
🕐 Current timestamp for filename: 2026-01-02 10:30:00
✅ Initial data file created successfully!
📄 File path: /se_data_20260102_1030.csv
```

### File Rotation:
```
🔄 5-MINUTE BATCH COMPLETE!
📄 Previous file: /se_data_20260102_1030.csv
📁 New filename: /se_data_20260102_1035.csv
```

### Data Writing:
```
📝 Writing sensor data to: /se_data_20260102_1030.csv
✅ Data written and verified successfully
```

### Statistics:
```
Current File: /se_data_20260102_1030.csv
```

The filename format has been successfully updated from "sensor_data" to "se_data" throughout the system.