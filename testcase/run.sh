#!/usr/bin/env bash
# set -x

script_file=${BASH_SOURCE[0]}
script_name=$(basename "${script_file}")
script_root=$(cd $(dirname "${script_file}") && pwd)

Green='\033[0;32m'
On_Red='\033[41m'
Color_Off='\033[0m'

nignored=0
npass=0
notpass=0
nerror=0

n=0

for i in "${script_root}"/*.al; do
    n=$((n+1))
    fname=$(basename "$i")

    result=$(head -1 "$i" | grep "result:.*" | cut -d':' -f2)
    rcc=''

    if [[ ${result} = '' ]]; then
        rcc=$(head -1 "$i" | grep "rc:.*" | cut -d':' -f2)
    fi

    r=$("${script_root}"/../calc "$i" 2> /dev/null)
    rc=$?

    if [ $rc -eq 0 ]; then
        if [[ ${result// /} = ${r// /} ]]; then
            npass=$((npass+1))
            echo -e "${Green}PASS${Color_Off} $fname"
        else
            notpass=$((notpass+1))
            echo -e "${On_Red}NOT MATCH${Color_Off} expected: ${result// /}, calculated: ${r// /} $fname"
        fi
    else
        if [[ ${rcc} != '' ]]; then
            if [[ ${rcc// /} = ${rc// /} ]]; then
                npass=$((npass+1))
                echo -e "${Green}PASS${Color_Off} $fname"
            else
                nerror=$((nerror+1))
                echo -e "${On_Red}RC $rc ${Color_Off} $fname"
            fi
        else
            nignored=$((nignored+1))
            echo "ignore $fname";   # no result set
        fi
    fi
done

echo
echo "${n} total, ${nignored} ignored, ${npass} pass, ${notpass} not pass, ${nerror} error"
