import subprocess
import os, time
import re
cmd = "./bin/run_classifier -c ./test/data/tc_09.json"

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
    pattern = r'class (\d+)'
    top1_results = re.findall(pattern, stdout)
    if len(top1_results) == 0:
        print(str(__file__) + " failure!!")
        print("************* LOG PRINT *************")
        print(stdout)
        failure_cnt += 1
    else:
        print(str(__file__) + " complete!!")
        for top1_result in top1_results:
            if top1_result in ["831","321","846","794"]:
                complete_cnt += 1
            else:
                failure_cnt += 1    
    i += 1

print("[dx-demo script test] {}, COMPLETE : {}, FAILURE : {}".format(os.path.basename(__file__), complete_cnt, failure_cnt))

if failure_cnt > 10:
    exit(-1)
else:
    exit(0)