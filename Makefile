all : flash

TARGET:=ds3231_config

TARGET_MCU?=CH32V003
include /Users/timdoug/ch32fun/ch32fun/ch32fun.mk

flash : cv_flash
clean : cv_clean