#pragma once
#define  MS 0
//#define 

#include "gdal_priv.h"
#include "ips.h"
//#include "RpcCore.h"

struct Jitter
{
	double amplitude;
	double period;
	double frequency;
	double phase;
};

class CImageMatching
{
public:
	CImageMatching(void);
	~CImageMatching(void);

	//bool ReadMatchPara(string strOrderXml);
	bool SetAnalysisPara(double sigma,int winy);
	//多光谱精度检验0/震颤检测1

	
	bool DoMatch(string strOrderXml);

	bool DoParallaxCheck();
	
	template<typename T>
	bool GenerateParallaxImage(GDALDataset* pDs1,GDALDataset* pDs2,GDALDataType gdt);
	
	bool AnalyzeParallaxImage(string paraimg,string restxt);
	bool AnalyzeParallaxImage(string paraimg,string outimg, string stretchimg,string restxt);
	template<typename T>
	bool ParallaxImageAnalysis(GDALDataset* pDS,GDALDataType gdt,string outimg, string stretchimg,string strOutfileName);
	template<typename T>
	bool ErrorCalculator(T * Lv, int width, double sigma,double &aver,int &ff);
	template<typename T>
	bool ErrorCalculator(T * Lv, int width, double &aver,int &ff);
	string GenerateResultFilePath(string strInputPath, string strReferPath);
	string GenerateResultFilePath(string strInputPath, int nInputBand,int nReferBand);

	//获取初值
	bool updateDistance();
	//计算偏移量初值
	bool DoEstimateShift(string fpoints);


public:

	//输入图像
	string m_strInputImg;
	string m_strReferImg;

	string m_strInputImgPathName;

	int m_nImageNum;
	int m_nFirstNum;

	string m_nImgTimeFile;
	
   //输出
	string m_strOutPath;
	string m_strtmppathname;

	//匹配参数
	int m_sizeX;
	int m_sizeY;	
	int m_nCorWinX;
	int m_nCorWinY;
	int m_nLSWinX;
	int m_nLSWinY;
	double m_nCoef;
	int m_nLineDistance;
	int m_nSampleDistance;
	int m_nSampleBegin;
	int m_nSampleEnd;
	int m_nLineBegin;
	int m_nLineEnd;
	int m_ninterval;
	int m_nSearchRow;
	int m_nSearchCol;

	bool m_bcheck;//使用最小二乘匹配参数 ；使用匹配重心化点
	string m_strSubpix;

    double	m_nsigma;//粗差剔除阈值，1表示一倍中误差，依次类推


	//int m_nSampleSegment;
	//int m_nSampleSegNo;

	//bool m_b1or2;//两个单波段图像：0；一个多波段图像：1
	//bool m_bsimu;//是否使用虚拟化影像

	int m_nInWidth;
	int m_nInHeight;
	int m_nReWidth;
	int m_nReHeight;
	int m_xcnt,m_ycnt;

	//int m_nScaleX;
	//int m_nScaleY;

	vector<double>  m_nxSsubpix;
	vector<double>  m_nySsubpix;
	vector<double>  m_nxDsubpix;
	vector<double>  m_nyDsubpix;
};

template<typename T>
bool CorreMatch(T *pSource,int nSWidth,int nSHeight, T *pDest, int nDWidth,int nDHeight,int nWinx,int nWiny, double &coef,int nSearchCol,int m_nSearchRow,
				int xOri,int yOri,int xDini,int yDini,int &xDMatch,int &yDMatch);
template<typename T>
bool LoadLSMMatch(T *pSource,int nSWidth,int nSHeight, T *pDest, int nDWidth,int nDHeight,int nWinx,int nWiny, double &coef,
				  int xSMatch,int ySMatch,int xDMatch,int yDMatch,double &xSSub,double &ySSub, double &xDSub,double &yDSub,double a[6],bool bcheck);

