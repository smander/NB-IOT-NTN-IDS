.PHONY: build test sim train quantize export experiments plots clean

build:
	@mkdir -p build && cd build && cmake .. -DCMAKE_BUILD_TYPE=Release && cmake --build .

debug:
	@mkdir -p build && cd build && cmake .. -DCMAKE_BUILD_TYPE=Debug && cmake --build .

test: build
	@cd build && ctest --output-on-failure

sim: build
	@./build/tq_ids_sim --config experiments/configs/e2_cri_iridium.cfg

train:
	@cd train && python train_model.py

quantize:
	@cd train && python turboquant_compress.py && python baseline_quantize.py

export:
	@cd train && python export_c_header.py

experiments:
	@bash experiments/run_all.sh

plots:
	@cd analysis && python plot_e1_pareto.py && python plot_e2_cri_timeline.py && \
	 python plot_e3_gap_stress.py && python plot_e4_heatmap.py && \
	 python plot_e5_energy.py && python plot_e6_sweep.py

clean:
	@rm -rf build/
