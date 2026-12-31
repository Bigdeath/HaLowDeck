#!/bin/sh
set -eu
/app/jollywell/ota-state /conf/jollywell rollback
echo 'ROLLBACK'
