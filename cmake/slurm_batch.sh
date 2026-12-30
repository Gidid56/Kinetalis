#!/bin/bash
#SBATCH --job-name=kinetalis
#SBATCH --ntasks=1
#SBATCH --mem=125G
#SBATCH --cpus-per-task=28
#SBATCH --time=21-00:00:00
#SBATCH --output=slurm/%x-%j.out
#SBATCH --error=slurm/%x-%j.err
#SBATCH --mail-type=END,FAIL
#SBATCH --mail-user=gideon.henkelmann@tuhh.de
#SBATCH --constraint=OS9

set -euo pipefail

module load gcc/14.2.0

export LD_LIBRARY_PATH="$(dirname "$(g++ -print-file-name=libstdc++.so.6)"):${LD_LIBRARY_PATH:-}"

executable="${1:?Supply the batch executable}"
campaign="${2:?Supply a campaign ID after the executable}"

case "$#" in
    2)
        srun "$executable" "$campaign" --concurrency "$SLURM_CPUS_PER_TASK" --results-dir "$WORK/kinetalis/"
        ;;
    3)
        if [[ "$3" == "--postprocess" ]]; then
            srun "$executable" "$campaign" --postprocess --results-dir "$WORK/kinetalis/"
            exit
        fi
        directory="${3:?Supply the saved campaign directory}"
        if [[ "$directory" != /* ]]; then
            directory="$WORK/kinetalis/$directory"
        fi
        srun "$executable" "$campaign" --postprocess "$directory"
        ;;
    *)
        echo "Expected executable, campaign ID, and optionally --postprocess or a saved campaign directory." >&2
        exit 1
        ;;
esac
