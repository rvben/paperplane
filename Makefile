.PHONY: check
check:
	./test.sh
	python3 tools/check_public_tree.py
