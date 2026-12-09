#pragma once
                                                                               
#include <cstddef>                                                                             
#include <cstdint>                                                                             
                                                                                                
namespace norflash {                                                                           
                                                                                                
    enum class E_SPI_MODE {                                                                           
        MODE0,                                                                                     
        MODE1,                                                                                     
        MODE2,                                                                                     
        MODE3,                                                                                     
    };                                                                                             
                                                                                                    
    // SPI 传输抽象接口（硬件无关)                                
    class SpiBackend {                                                                             
    public:                                                                                        
        virtual ~SpiBackend() = default;                                                           
                                                                                                    
        virtual int open(const char* dev) = 0;                                                     
        virtual int close() = 0;                                                                   
                                                                                                    
        // 一次完整 SPI 事务：同时发 tx、收 rx（全双工）                                           
        virtual int transfer(const uint8_t* tx, uint8_t* rx, size_t len) = 0;                      
                                                                                                    
        virtual int set_cs(bool assert) = 0;                                                       
        virtual int set_speed(uint32_t hz) = 0;                                                    
        virtual int set_mode(E_SPI_MODE mode) = 0;                                                    
    };                                                                                             

} // namespace norflash 