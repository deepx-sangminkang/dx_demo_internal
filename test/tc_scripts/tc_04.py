import subprocess
import os, time
import re
cmd = "./bin/od_segmentation -m0 ./assets/models/YoloV7.dxnn -p0 3 -m1 ./assets/models/DeepLabV3PlusMobileNetV2_2.dxnn -p1 0 -i sample/8.jpg"

complete_cnt = 0
failure_cnt = 0
retry_count = 0
i = 0
while i < 10:
    result = subprocess.Popen(cmd.split(" "), universal_newlines=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    try:
        stdout, _ = result.communicate(timeout=10)
    except subprocess.TimeoutExpired:
        print("[dx-demo notice] timeout. terminate process!!")
        print("restart test .... after 3 seconds")
        time.sleep(3)
        retry_count += 1
        if retry_count >= 3:
            print("maximum retry count reached. exit test.")
            result.terminate()
            stdout, _ = result.communicate()
        else: 
            continue
    found_bbox = re.search(r"Detected (\d+) boxes.", stdout)
    if "Result saved to result.jpg" in stdout and (int(found_bbox.group(1)) > 0 and int(found_bbox.group(1)) < 22):
        print(str(__file__) + " complete!!")
        complete_cnt += 1
    else:
        print(str(__file__) + " failure!!")
        print("************* LOG PRINT *************")
        print(stdout)
        failure_cnt += 1
    i += 1

print("[dx-demo script test] {}, COMPLETE : {}, FAILURE : {}".format(os.path.basename(__file__), complete_cnt, failure_cnt))

if failure_cnt > 0:
    exit(-1)
else:
    exit(0)