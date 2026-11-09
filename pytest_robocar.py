# SPDX-FileCopyrightText: 2022-2026 Espressif Systems (Shanghai) CO LTD
# SPDX-License-Identifier: CC0-1.0
from typing import Callable

import pytest
from pytest_embedded_idf.dut import IdfDut
from pytest_embedded_idf.utils import idf_parametrize


@pytest.mark.generic
@idf_parametrize('target', ['esp32'], indirect=['target'])
def test_robocar_boots(
    dut: IdfDut,
    log_minimum_free_heap_size: Callable[..., None],
) -> None:
    dut.expect('TB6612FNG initialized; STBY held low')
    dut.expect('Commands: start, stop, reset, forward, reverse, left, right')
    dut.expect('run_id,timestamp_us,task,event,release_us,start_us,finish_us')
    log_minimum_free_heap_size()

