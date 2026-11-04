from pathlib import Path

def count_c_and_h_lines():
    current_dir = Path(".")
    patterns = ["*.c"]
    found_files = []
    
    for pattern in patterns:
        found_files.extend(current_dir.rglob(pattern))
        
    if not found_files:
        return

    core_lines = 0
    feature_lines = 0

    for file_path in sorted(found_files):
        if "dep" in str(file_path) or "nob" in str(file_path):
            continue
        with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
            lines = sum(1 for _ in f)
        if "feature" in str(file_path):
            feature_lines += lines
        else:
            core_lines += lines
        print(file_path)

    print(f"{'Core Lines:'} | {core_lines}")
    print(f"{'Feature Lines:'} | {feature_lines}")
    print(f"{'Total Lines:'} | {core_lines + feature_lines}")

if __name__ == "__main__":
    count_c_and_h_lines()
